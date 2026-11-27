package com.unotes.android.data.auth

import android.content.Context
import android.content.Intent
import android.net.Uri
import com.unotes.android.BuildConfig
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import net.openid.appauth.AuthorizationException
import net.openid.appauth.AuthorizationRequest
import net.openid.appauth.AuthorizationResponse
import net.openid.appauth.AuthorizationService
import net.openid.appauth.AuthorizationServiceConfiguration
import net.openid.appauth.CodeVerifierUtil
import net.openid.appauth.GrantTypeValues
import net.openid.appauth.ResponseTypeValues
import net.openid.appauth.TokenRequest
import net.openid.appauth.TokenResponse
import okhttp3.FormBody
import okhttp3.OkHttpClient
import okhttp3.Request
import java.io.IOException
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException

data class AuthStateSnapshot(
    val isAuthenticated: Boolean,
    val userEmail: String? = null,
    val userName: String? = null,
)

/**
 * Управляет OAuth 2.0 + PKCE авторизацией Google Drive через AppAuth
 * и потокобезопасным обновлением токена доступа.
 */
class AuthManager(
    context: Context,
    val tokenStorage: TokenStorage = TokenStorage(context),
    private val httpClient: OkHttpClient = OkHttpClient(),
) {

    private val appContext = context.applicationContext
    private val authorizationService = AuthorizationService(appContext)
    private val refreshMutex = Mutex()

    private val serviceConfig = AuthorizationServiceConfiguration(
        Uri.parse(AUTH_ENDPOINT),
        Uri.parse(TOKEN_ENDPOINT),
    )

    private val _authState = MutableStateFlow(readSnapshot())
    val authState: StateFlow<AuthStateSnapshot> = _authState.asStateFlow()

    fun isAuthenticated(): Boolean = tokenStorage.hasSession()

    /**
     * Формирует Intent для запуска системного Custom Tabs / браузера с PKCE (S256).
     */
    fun createAuthorizationIntent(): Intent {
        val clientId = requireClientId()
        val request = AuthorizationRequest.Builder(
            serviceConfig,
            clientId,
            ResponseTypeValues.CODE,
            redirectUriForClientId(clientId),
        )
            .setScope(DRIVE_SCOPE)
            .setCodeVerifier(CodeVerifierUtil.generateRandomCodeVerifier())
            .setPrompt("consent")
            .setAdditionalParameters(mapOf("access_type" to "offline"))
            .build()

        return authorizationService.getAuthorizationRequestIntent(request)
    }

    /**
     * Обрабатывает результат авторизации из ActivityResultLauncher и обменивает code на токены (без client_secret).
     */
    suspend fun handleAuthorizationResult(data: Intent?): Result<Unit> {
        if (data == null) {
            return Result.failure(IllegalStateException("Authorization cancelled"))
        }

        val response = AuthorizationResponse.fromIntent(data)
        val exception = AuthorizationException.fromIntent(data)
        if (exception != null) {
            return Result.failure(exception)
        }
        if (response == null) {
            return Result.failure(IllegalStateException("Missing authorization response"))
        }

        return runCatching {
            val tokenResponse = performTokenRequest(response.createTokenExchangeRequest())
            saveTokenResponse(tokenResponse, fallbackRefreshToken = null)
        }
    }

    /**
     * Возвращает актуальный access_token, обновляя его через refresh_token под Mutex при истечении или принудительно (401).
     * При передаче failedAccessToken повторный refresh не выполняется, если другой поток уже обновил токен.
     * Возвращает null, если пользователь не авторизован или сессия отозвана (invalid_grant).
     */
    suspend fun getValidAccessToken(
        forceRefresh: Boolean = false,
        failedAccessToken: String? = null,
    ): String? {
        if (!forceRefresh && tokenStorage.isAccessTokenValid(TOKEN_EXPIRY_SKEW_MS)) {
            return tokenStorage.getAccessToken()
        }

        return refreshMutex.withLock {
            val currentToken = tokenStorage.getAccessToken()
            val alreadyRefreshedByAnotherCoroutine =
                forceRefresh && failedAccessToken != null && currentToken != null && currentToken != failedAccessToken

            if ((!forceRefresh || alreadyRefreshedByAnotherCoroutine) &&
                tokenStorage.isAccessTokenValid(TOKEN_EXPIRY_SKEW_MS)
            ) {
                return@withLock currentToken
            }

            val refreshToken = tokenStorage.getRefreshToken() ?: return@withLock null
            val refreshRequest = TokenRequest.Builder(serviceConfig, requireClientId())
                .setGrantType(GrantTypeValues.REFRESH_TOKEN)
                .setRefreshToken(refreshToken)
                .setScope(DRIVE_SCOPE)
                .build()

            try {
                val tokenResponse = performTokenRequest(refreshRequest)
                saveTokenResponse(tokenResponse, fallbackRefreshToken = refreshToken)
                tokenStorage.getAccessToken()
            } catch (ex: AuthorizationException) {
                if (ex.type == AuthorizationException.TYPE_OAUTH_TOKEN_ERROR) {
                    tokenStorage.clear()
                    publishSnapshot()
                    null
                } else {
                    throw IOException("Failed to refresh Google OAuth token", ex)
                }
            }
        }
    }

    fun updateUserInfo(email: String, name: String) {
        tokenStorage.saveUserInfo(email, name)
        publishSnapshot()
    }

    suspend fun signOut() {
        val tokenToRevoke = tokenStorage.getRefreshToken() ?: tokenStorage.getAccessToken()
        if (!tokenToRevoke.isNullOrBlank()) {
            withContext(Dispatchers.IO) {
                runCatching {
                    val body = FormBody.Builder()
                        .add("token", tokenToRevoke)
                        .build()
                    val request = Request.Builder()
                        .url(REVOKE_ENDPOINT)
                        .post(body)
                        .build()
                    httpClient.newCall(request).execute().close()
                }
            }
        }
        tokenStorage.clear()
        publishSnapshot()
    }

    fun dispose() {
        authorizationService.dispose()
    }

    private suspend fun performTokenRequest(request: TokenRequest): TokenResponse =
        suspendCancellableCoroutine { continuation ->
            authorizationService.performTokenRequest(request) { response, exception ->
                if (!continuation.isActive) return@performTokenRequest
                when {
                    response != null -> continuation.resume(response)
                    exception != null -> continuation.resumeWithException(exception)
                    else -> continuation.resumeWithException(
                        IllegalStateException("Empty token response from AppAuth"),
                    )
                }
            }
        }

    private fun saveTokenResponse(
        tokenResponse: TokenResponse,
        fallbackRefreshToken: String?,
    ) {
        val accessToken = tokenResponse.accessToken
            ?: throw IllegalStateException("Token response did not contain access_token")
        val expiresAt = tokenResponse.accessTokenExpirationTime
            ?: (System.currentTimeMillis() + FALLBACK_TOKEN_TTL_MS)
        val refreshToken = tokenResponse.refreshToken?.takeIf { it.isNotBlank() }
            ?: fallbackRefreshToken

        tokenStorage.saveTokens(
            accessToken = accessToken,
            refreshToken = refreshToken,
            expiresAtMillis = expiresAt,
        )
        publishSnapshot()
    }

    private fun publishSnapshot() {
        _authState.value = readSnapshot()
    }

    private fun readSnapshot(): AuthStateSnapshot = AuthStateSnapshot(
        isAuthenticated = tokenStorage.hasSession(),
        userEmail = tokenStorage.getUserEmail(),
        userName = tokenStorage.getUserName(),
    )

    companion object {
        val CLIENT_ID: String = BuildConfig.GOOGLE_OAUTH_CLIENT_ID
        const val DRIVE_SCOPE = "https://www.googleapis.com/auth/drive.file"

        private const val AUTH_ENDPOINT = "https://accounts.google.com/o/oauth2/v2/auth"
        private const val TOKEN_ENDPOINT = "https://oauth2.googleapis.com/token"
        private const val REVOKE_ENDPOINT = "https://oauth2.googleapis.com/revoke"
        private const val TOKEN_EXPIRY_SKEW_MS = 60_000L
        private const val FALLBACK_TOKEN_TTL_MS = 3_600_000L

        @Volatile
        private var instance: AuthManager? = null

        fun getInstance(context: Context): AuthManager {
            return instance ?: synchronized(this) {
                instance ?: AuthManager(context.applicationContext).also { instance = it }
            }
        }

        private fun requireClientId(): String {
            return CLIENT_ID.takeIf { it.isNotBlank() }
                ?: throw IllegalStateException(
                    "google.oauth.client.id is not configured in local.properties",
                )
        }

        fun redirectSchemeForClientId(clientId: String = CLIENT_ID): String {
            val prefix = clientId.substringBefore(".apps.googleusercontent.com", "").trim()
            return if (prefix.isNotBlank()) {
                "com.googleusercontent.apps.$prefix"
            } else {
                "com.unotes.android"
            }
        }

        fun redirectUriForClientId(clientId: String = CLIENT_ID): Uri =
            Uri.parse("${redirectSchemeForClientId(clientId)}:/oauth2redirect")
    }
}
