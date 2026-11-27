package com.unotes.android.data.auth

import android.content.Context
import android.content.SharedPreferences
import androidx.security.crypto.EncryptedSharedPreferences
import androidx.security.crypto.MasterKey
import java.io.IOException
import java.security.GeneralSecurityException

/**
 * Хранилище OAuth-токенов, профиля пользователя и ID корневой папки Google Drive
 * на базе EncryptedSharedPreferences (Android Keystore).
 */
class TokenStorage(context: Context) {

    private val appContext = context.applicationContext
    private val lock = Any()
    private val prefs: SharedPreferences = createEncryptedPrefs()

    fun saveTokens(
        accessToken: String,
        refreshToken: String?,
        expiresAtMillis: Long,
    ) {
        synchronized(lock) {
            prefs.edit().apply {
                putString(KEY_ACCESS_TOKEN, accessToken)
                if (!refreshToken.isNullOrBlank()) {
                    putString(KEY_REFRESH_TOKEN, refreshToken)
                }
                putLong(KEY_EXPIRES_AT, expiresAtMillis)
                apply()
            }
        }
    }

    fun getAccessToken(): String? = synchronized(lock) {
        prefs.getString(KEY_ACCESS_TOKEN, null)?.takeIf { it.isNotBlank() }
    }

    fun getRefreshToken(): String? = synchronized(lock) {
        prefs.getString(KEY_REFRESH_TOKEN, null)?.takeIf { it.isNotBlank() }
    }

    fun getExpiresAtMillis(): Long = synchronized(lock) {
        prefs.getLong(KEY_EXPIRES_AT, 0L)
    }

    fun isAccessTokenValid(skewMillis: Long = DEFAULT_EXPIRY_SKEW_MS): Boolean = synchronized(lock) {
        val token = prefs.getString(KEY_ACCESS_TOKEN, null)
        val expiresAt = prefs.getLong(KEY_EXPIRES_AT, 0L)
        !token.isNullOrBlank() && expiresAt > 0L && System.currentTimeMillis() < (expiresAt - skewMillis)
    }

    fun hasSession(): Boolean = synchronized(lock) {
        !getRefreshToken().isNullOrBlank() || isAccessTokenValid()
    }

    fun saveUserInfo(email: String, name: String) {
        synchronized(lock) {
            prefs.edit()
                .putString(KEY_USER_EMAIL, email)
                .putString(KEY_USER_NAME, name)
                .apply()
        }
    }

    fun getUserEmail(): String? = synchronized(lock) {
        prefs.getString(KEY_USER_EMAIL, null)?.takeIf { it.isNotBlank() }
    }

    fun getUserName(): String? = synchronized(lock) {
        prefs.getString(KEY_USER_NAME, null)?.takeIf { it.isNotBlank() }
    }

    fun saveDriveFolderId(folderId: String) {
        synchronized(lock) {
            prefs.edit()
                .putString(KEY_DRIVE_FOLDER_ID, folderId)
                .apply()
        }
    }

    fun getDriveFolderId(): String? = synchronized(lock) {
        prefs.getString(KEY_DRIVE_FOLDER_ID, null)?.takeIf { it.isNotBlank() }
    }

    fun saveLastSyncAt(isoTimestamp: String) {
        synchronized(lock) {
            prefs.edit()
                .putString(KEY_LAST_SYNC_AT, isoTimestamp)
                .apply()
        }
    }

    fun getLastSyncAt(): String? = synchronized(lock) {
        prefs.getString(KEY_LAST_SYNC_AT, null)?.takeIf { it.isNotBlank() }
    }

    fun clear() {
        synchronized(lock) {
            prefs.edit().clear().apply()
        }
    }

    private fun createEncryptedPrefs(): SharedPreferences {
        return try {
            buildEncryptedPrefs()
        } catch (_: GeneralSecurityException) {
            appContext.deleteSharedPreferences(PREFS_FILE_NAME)
            buildEncryptedPrefs()
        } catch (_: IOException) {
            appContext.deleteSharedPreferences(PREFS_FILE_NAME)
            buildEncryptedPrefs()
        }
    }

    private fun buildEncryptedPrefs(): SharedPreferences {
        val masterKey = MasterKey.Builder(appContext)
            .setKeyScheme(MasterKey.KeyScheme.AES256_GCM)
            .build()

        return EncryptedSharedPreferences.create(
            appContext,
            PREFS_FILE_NAME,
            masterKey,
            EncryptedSharedPreferences.PrefKeyEncryptionScheme.AES256_SIV,
            EncryptedSharedPreferences.PrefValueEncryptionScheme.AES256_GCM,
        )
    }

    companion object {
        private const val PREFS_FILE_NAME = "unotes_auth_prefs"
        private const val KEY_ACCESS_TOKEN = "access_token"
        private const val KEY_REFRESH_TOKEN = "refresh_token"
        private const val KEY_EXPIRES_AT = "expires_at"
        private const val KEY_USER_EMAIL = "user_email"
        private const val KEY_USER_NAME = "user_name"
        private const val KEY_DRIVE_FOLDER_ID = "drive_folder_id"
        private const val KEY_LAST_SYNC_AT = "last_sync_at"
        private const val DEFAULT_EXPIRY_SKEW_MS = 60_000L
    }
}
