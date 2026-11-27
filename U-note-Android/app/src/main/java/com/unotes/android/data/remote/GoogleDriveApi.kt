package com.unotes.android.data.remote

import com.unotes.android.data.auth.AuthManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlinx.serialization.Serializable
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.add
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put
import kotlinx.serialization.json.putJsonArray
import okhttp3.HttpUrl.Companion.toHttpUrl
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.MediaType.Companion.toMediaTypeOrNull
import okhttp3.MultipartBody
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody
import java.io.IOException

class DriveAuthException(
    message: String,
    cause: Throwable? = null,
) : IOException(message, cause)

class DriveApiException(
    val statusCode: Int,
    message: String,
) : IOException(message)

data class DriveUserInfo(
    val displayName: String = "",
    val emailAddress: String = "",
)

data class DriveFileMetadata(
    val id: String = "",
    val name: String = "",
    val mimeType: String = "",
    val modifiedTime: String = "",
    val trashed: Boolean = false,
    val size: Long = 0L,
)

data class DriveFileListPage(
    val files: List<DriveFileMetadata>,
    val nextPageToken: String = "",
)

@Serializable
private data class AboutResponseDto(
    val user: AboutUserDto? = null,
)

@Serializable
private data class AboutUserDto(
    val displayName: String = "",
    val emailAddress: String = "",
)

@Serializable
private data class FileListResponseDto(
    val nextPageToken: String = "",
    val files: List<DriveFileDto> = emptyList(),
)

@Serializable
private data class DriveFileDto(
    val id: String = "",
    val name: String = "",
    val mimeType: String = "",
    val modifiedTime: String = "",
    val trashed: Boolean = false,
    val size: String? = null,
)

@Serializable
private data class DriveErrorEnvelopeDto(
    val error: DriveErrorBodyDto? = null,
)

@Serializable
private data class DriveErrorBodyDto(
    val message: String = "",
)

/**
 * Клиент Google Drive REST API v3 на OkHttp + Kotlinx Serialization
 * с автоматическим однократным retry после 401 и обновлением токена.
 */
class GoogleDriveApi(
    private val authManager: AuthManager,
    private val httpClient: OkHttpClient = OkHttpClient(),
) {

    private val json = Json {
        ignoreUnknownKeys = true
    }

    suspend fun fetchUserInfo(): DriveUserInfo {
        val url = DRIVE_ABOUT_URL.toHttpUrl().newBuilder()
            .addQueryParameter("fields", "user(displayName,emailAddress)")
            .build()

        val body = executeAuthorized { token ->
            Request.Builder()
                .url(url)
                .header("Authorization", "Bearer $token")
                .get()
                .build()
        }.decodeToString()

        val dto = json.decodeFromString<AboutResponseDto>(body)
        return DriveUserInfo(
            displayName = dto.user?.displayName.orEmpty(),
            emailAddress = dto.user?.emailAddress.orEmpty(),
        )
    }

    suspend fun findFolder(folderName: String): String? {
        val escapedName = escapeDriveQuery(folderName)
        val query = "name='$escapedName' and mimeType='$FOLDER_MIME_TYPE' and 'root' in parents and trashed=false"
        val url = DRIVE_FILES_URL.toHttpUrl().newBuilder()
            .addQueryParameter("q", query)
            .addQueryParameter("fields", "files(id,name)")
            .addQueryParameter("spaces", "drive")
            .build()

        val body = executeAuthorized { token ->
            Request.Builder()
                .url(url)
                .header("Authorization", "Bearer $token")
                .get()
                .build()
        }.decodeToString()

        val response = json.decodeFromString<FileListResponseDto>(body)
        return response.files.firstOrNull()?.id?.takeIf { it.isNotBlank() }
    }

    suspend fun createFolder(folderName: String): String {
        val metadataJson = buildJsonObject {
            put("name", folderName)
            put("mimeType", FOLDER_MIME_TYPE)
            putJsonArray("parents") { add("root") }
        }.toString()

        val body = executeAuthorized { token ->
            Request.Builder()
                .url(DRIVE_FILES_URL)
                .header("Authorization", "Bearer $token")
                .post(metadataJson.toRequestBody(JSON_MEDIA_TYPE))
                .build()
        }.decodeToString()

        val created = json.decodeFromString<DriveFileDto>(body)
        return created.id.takeIf { it.isNotBlank() }
            ?: throw DriveApiException(500, "Google Drive did not return folder id")
    }

    suspend fun listFiles(folderId: String, pageToken: String? = null): DriveFileListPage {
        val escapedFolderId = escapeDriveQuery(folderId)
        val url = DRIVE_FILES_URL.toHttpUrl().newBuilder()
            .addQueryParameter("q", "'$escapedFolderId' in parents")
            .addQueryParameter("fields", "nextPageToken,files(id,name,mimeType,modifiedTime,trashed,size)")
            .addQueryParameter("pageSize", "100")
            .apply {
                if (!pageToken.isNullOrBlank()) {
                    addQueryParameter("pageToken", pageToken)
                }
            }
            .build()

        val body = executeAuthorized { token ->
            Request.Builder()
                .url(url)
                .header("Authorization", "Bearer $token")
                .get()
                .build()
        }.decodeToString()

        val dto = json.decodeFromString<FileListResponseDto>(body)
        return DriveFileListPage(
            files = dto.files.map { it.toDomain() },
            nextPageToken = dto.nextPageToken,
        )
    }

    suspend fun downloadFile(fileId: String): ByteArray {
        val url = "$DRIVE_FILES_URL/$fileId".toHttpUrl().newBuilder()
            .addQueryParameter("alt", "media")
            .build()

        return executeAuthorized { token ->
            Request.Builder()
                .url(url)
                .header("Authorization", "Bearer $token")
                .get()
                .build()
        }
    }

    suspend fun uploadMultipartFile(
        existingFileId: String?,
        fileName: String,
        folderId: String,
        mimeType: String,
        data: ByteArray,
    ): DriveFileMetadata {
        val isUpdate = !existingFileId.isNullOrBlank()
        val metadataJson = buildJsonObject {
            put("name", fileName)
            if (!isUpdate && folderId.isNotBlank()) {
                putJsonArray("parents") { add(folderId) }
            }
        }.toString()

        val baseUrl = if (isUpdate) "$DRIVE_UPLOAD_URL/$existingFileId" else DRIVE_UPLOAD_URL
        val url = baseUrl.toHttpUrl().newBuilder()
            .addQueryParameter("uploadType", "multipart")
            .addQueryParameter("fields", "id,name,mimeType,modifiedTime,trashed,size")
            .build()

        val payloadMediaType = mimeType.toMediaTypeOrNull() ?: "application/octet-stream".toMediaType()

        val body = executeAuthorized { token ->
            val multipartBody = MultipartBody.Builder()
                .setType(MULTIPART_RELATED_MEDIA_TYPE)
                .addPart(metadataJson.toRequestBody(JSON_MEDIA_TYPE))
                .addPart(data.toRequestBody(payloadMediaType))
                .build()

            Request.Builder()
                .url(url)
                .header("Authorization", "Bearer $token")
                .method(if (isUpdate) "PATCH" else "POST", multipartBody)
                .build()
        }.decodeToString()

        return json.decodeFromString<DriveFileDto>(body).toDomain()
    }

    suspend fun trashFile(fileId: String) {
        val payload = buildJsonObject {
            put("trashed", true)
        }.toString()

        try {
            executeAuthorized { token ->
                Request.Builder()
                    .url("$DRIVE_FILES_URL/$fileId")
                    .header("Authorization", "Bearer $token")
                    .patch(payload.toRequestBody(JSON_MEDIA_TYPE))
                    .build()
            }
        } catch (ex: DriveApiException) {
            if (ex.statusCode == 404) {
                return
            }
            throw ex
        }
    }

    private suspend fun executeAuthorized(requestFactory: (token: String) -> Request): ByteArray =
        withContext(Dispatchers.IO) {
            val initialToken = authManager.getValidAccessToken()
                ?: throw DriveAuthException("Google account is not authenticated")

            val firstResult = executeSingle(requestFactory(initialToken))
            if (firstResult.statusCode == 401) {
                val refreshedToken = authManager.getValidAccessToken(
                    forceRefresh = true,
                    failedAccessToken = initialToken,
                ) ?: throw DriveAuthException("Google OAuth session expired")

                val retryResult = executeSingle(requestFactory(refreshedToken))
                return@withContext unwrapResult(retryResult)
            }

            unwrapResult(firstResult)
        }

    private fun executeSingle(request: Request): HttpResult {
        httpClient.newCall(request).execute().use { response ->
            val bytes = response.body?.bytes() ?: ByteArray(0)
            return HttpResult(
                statusCode = response.code,
                body = bytes,
                fallbackMessage = response.message.ifBlank { "HTTP ${response.code}" },
            )
        }
    }

    private fun unwrapResult(result: HttpResult): ByteArray {
        if (result.statusCode in 200..299) {
            return result.body
        }
        val rawBody = result.body.decodeToString()
        val apiMessage = runCatching {
            json.decodeFromString<DriveErrorEnvelopeDto>(rawBody).error?.message
        }.getOrNull()?.takeIf { it.isNotBlank() }

        if (result.statusCode == 401) {
            throw DriveAuthException(apiMessage ?: "Unauthorized (401)")
        }
        throw DriveApiException(result.statusCode, apiMessage ?: result.fallbackMessage)
    }

    private fun DriveFileDto.toDomain(): DriveFileMetadata = DriveFileMetadata(
        id = id,
        name = name,
        mimeType = mimeType,
        modifiedTime = modifiedTime,
        trashed = trashed,
        size = size?.toLongOrNull() ?: 0L,
    )

    private fun escapeDriveQuery(value: String): String =
        value.replace("\\", "\\\\").replace("'", "\\'")

    private class HttpResult(
        val statusCode: Int,
        val body: ByteArray,
        val fallbackMessage: String,
    )

    companion object {
        private const val DRIVE_FILES_URL = "https://www.googleapis.com/drive/v3/files"
        private const val DRIVE_UPLOAD_URL = "https://www.googleapis.com/upload/drive/v3/files"
        private const val DRIVE_ABOUT_URL = "https://www.googleapis.com/drive/v3/about"
        private const val FOLDER_MIME_TYPE = "application/vnd.google-apps.folder"
        private val JSON_MEDIA_TYPE = "application/json; charset=UTF-8".toMediaType()
        private val MULTIPART_RELATED_MEDIA_TYPE = "multipart/related".toMediaType()
    }
}
