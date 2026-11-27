package com.unotes.android.data.sync

import android.content.Context
import com.unotes.android.data.auth.AuthManager
import com.unotes.android.data.local.ImageCache
import com.unotes.android.data.local.NoteDao
import com.unotes.android.data.local.NoteJsonMapper
import com.unotes.android.data.local.UNotesDatabase
import com.unotes.android.data.local.toDomain
import com.unotes.android.data.remote.DriveApiException
import com.unotes.android.data.remote.DriveAuthException
import com.unotes.android.data.remote.DriveFileMetadata
import com.unotes.android.data.remote.GoogleDriveApi
import com.unotes.android.domain.model.Note
import com.unotes.android.domain.model.NoteAttachment
import com.unotes.android.domain.model.SyncOperation
import com.unotes.android.domain.model.currentUtcIso
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import java.io.File
import java.time.Instant
import java.time.OffsetDateTime

data class SyncStateSnapshot(
    val isSyncing: Boolean = false,
    val lastSyncIso: String = "",
    val lastError: String? = null,
)

sealed interface SyncResult {
    data object Success : SyncResult
    data object NotAuthenticated : SyncResult
    data class AuthError(val message: String) : SyncResult
    data class RetryableError(val message: String) : SyncResult
}

private enum class ConflictResolution {
    KeepLocal,
    ApplyRemote,
    DeleteLocal,
}

/**
 * Движок двусторонней синхронизации Room <-> Google Drive,
 * совместимый с форматом десктопного виджета U-Notes (папка "U-notes", schemaVersion = 1, LWW).
 */
class SyncEngine(
    context: Context,
    private val noteDao: NoteDao,
    private val imageCache: ImageCache,
    private val authManager: AuthManager,
    private val driveApi: GoogleDriveApi,
) {

    private val syncMutex = Mutex()
    private val tokenStorage = authManager.tokenStorage

    private val _syncState = MutableStateFlow(
        SyncStateSnapshot(
            isSyncing = false,
            lastSyncIso = tokenStorage.getLastSyncAt().orEmpty(),
            lastError = null,
        ),
    )
    val syncState: StateFlow<SyncStateSnapshot> = _syncState.asStateFlow()

    @Volatile
    private var syncRequestedWhileRunning = false

    suspend fun syncNow(): SyncResult {
        if (!authManager.isAuthenticated()) {
            return SyncResult.NotAuthenticated
        }

        if (syncMutex.isLocked) {
            syncRequestedWhileRunning = true
        }

        return syncMutex.withLock {
            var lastResult: SyncResult = SyncResult.Success
            do {
                syncRequestedWhileRunning = false
                lastResult = runSingleSyncCycle()
            } while (syncRequestedWhileRunning && lastResult is SyncResult.Success)
            lastResult
        }
    }

    private suspend fun runSingleSyncCycle(): SyncResult {
        if (!authManager.isAuthenticated()) {
            return SyncResult.NotAuthenticated
        }

        _syncState.value = _syncState.value.copy(
            isSyncing = true,
            lastError = null,
        )

        return try {
            fetchUserInfoIfNeeded()
            val folderId = ensureDriveFolderId()
            flushPendingQueue(folderId)
            val remoteFiles = listAllRemoteFiles(folderId)
            reconcileRemoteFiles(remoteFiles)
            downloadMissingImages()

            val syncedAt = currentUtcIso()
            tokenStorage.saveLastSyncAt(syncedAt)
            _syncState.value = SyncStateSnapshot(
                isSyncing = false,
                lastSyncIso = syncedAt,
                lastError = null,
            )
            SyncResult.Success
        } catch (ce: CancellationException) {
            _syncState.value = _syncState.value.copy(isSyncing = false)
            throw ce
        } catch (authEx: DriveAuthException) {
            val message = authEx.message ?: "Authentication required"
            _syncState.value = _syncState.value.copy(
                isSyncing = false,
                lastError = message,
            )
            SyncResult.AuthError(message)
        } catch (ex: Exception) {
            val message = ex.message ?: "Sync failed"
            _syncState.value = _syncState.value.copy(
                isSyncing = false,
                lastError = message,
            )
            SyncResult.RetryableError(message)
        }
    }

    private suspend fun fetchUserInfoIfNeeded() {
        if (!tokenStorage.getUserEmail().isNullOrBlank()) {
            return
        }
        runCatching {
            val user = driveApi.fetchUserInfo()
            if (user.emailAddress.isNotBlank()) {
                authManager.updateUserInfo(user.emailAddress, user.displayName)
            }
        }
    }

    private suspend fun ensureDriveFolderId(): String {
        val cachedId = tokenStorage.getDriveFolderId()
        if (!cachedId.isNullOrBlank()) {
            return cachedId
        }

        val foundId = driveApi.findFolder(DRIVE_FOLDER_NAME)
        val resolvedId = if (!foundId.isNullOrBlank()) {
            foundId
        } else {
            driveApi.createFolder(DRIVE_FOLDER_NAME)
        }
        tokenStorage.saveDriveFolderId(resolvedId)
        return resolvedId
    }

    private suspend fun flushPendingQueue(folderId: String) {
        while (true) {
            val item = noteDao.pendingOperations().firstOrNull() ?: break

            when (item.operation) {
                SyncOperation.UPLOAD_IMAGE -> handleUploadImage(item.seqId, item.attachmentId, folderId)
                SyncOperation.UPSERT_NOTE -> handleUpsertNote(item.seqId, item.noteId, folderId)
                SyncOperation.TRASH_IMAGE -> handleTrashItem(item.seqId, item.driveFileId, deleteNoteId = null)
                SyncOperation.TRASH_NOTE -> handleTrashItem(item.seqId, item.driveFileId, deleteNoteId = item.noteId)
                else -> noteDao.removeQueueEntry(item.seqId)
            }
        }
    }

    private suspend fun handleUploadImage(
        seqId: Long,
        attachmentId: String,
        folderId: String,
    ) {
        val attachment = noteDao.getAttachmentById(attachmentId)
        if (attachment == null || attachment.trashed || attachment.localPath.isBlank()) {
            noteDao.removeQueueEntry(seqId)
            return
        }
        if (attachment.driveFileId.isNotBlank()) {
            noteDao.removeQueueEntry(seqId)
            return
        }

        val localFile = File(attachment.localPath)
        if (!localFile.exists() || !localFile.isFile) {
            noteDao.removeQueueEntry(seqId)
            return
        }

        val bytes = withContext(Dispatchers.IO) { localFile.readBytes() }
        try {
            val uploaded = driveApi.uploadMultipartFile(
                existingFileId = null,
                fileName = attachment.fileName,
                folderId = folderId,
                mimeType = attachment.mimeType,
                data = bytes,
            )
            noteDao.setAttachmentDriveFileId(attachment.id, uploaded.id)
            noteDao.removeQueueEntry(seqId)
        } catch (ex: Exception) {
            noteDao.incrementRetryCount(seqId)
            throw ex
        }
    }

    private suspend fun handleUpsertNote(
        seqId: Long,
        noteId: String,
        folderId: String,
    ) {
        val note = noteDao.getNoteById(noteId)?.toDomain()
        if (note == null || note.trashed) {
            noteDao.removeQueueEntry(seqId)
            return
        }

        val jsonBytes = NoteJsonMapper.serializeToDriveJson(note).toByteArray(Charsets.UTF_8)
        val fileName = "note_${note.id}.json"

        try {
            val uploaded = try {
                driveApi.uploadMultipartFile(
                    existingFileId = note.driveFileId.ifBlank { null },
                    fileName = fileName,
                    folderId = folderId,
                    mimeType = JSON_MIME_TYPE,
                    data = jsonBytes,
                )
            } catch (apiEx: DriveApiException) {
                // Если файл на Drive был удалён вручную, создаём его заново
                if (apiEx.statusCode == 404 && note.driveFileId.isNotBlank()) {
                    driveApi.uploadMultipartFile(
                        existingFileId = null,
                        fileName = fileName,
                        folderId = folderId,
                        mimeType = JSON_MIME_TYPE,
                        data = jsonBytes,
                    )
                } else {
                    throw apiEx
                }
            }

            noteDao.setNoteSyncCompleted(note.id, uploaded.id, uploaded.modifiedTime)
            noteDao.removeQueueEntry(seqId)
        } catch (ex: Exception) {
            noteDao.incrementRetryCount(seqId)
            noteDao.setNoteSyncError(note.id)
            throw ex
        }
    }

    private suspend fun handleTrashItem(
        seqId: Long,
        driveFileId: String,
        deleteNoteId: String?,
    ) {
        if (driveFileId.isNotBlank()) {
            try {
                driveApi.trashFile(driveFileId)
            } catch (ex: Exception) {
                noteDao.incrementRetryCount(seqId)
                throw ex
            }
        }

        noteDao.removeQueueEntry(seqId)
        if (!deleteNoteId.isNullOrBlank()) {
            deleteLocalNoteAndFiles(deleteNoteId)
        }
    }

    private suspend fun listAllRemoteFiles(folderId: String): List<DriveFileMetadata> {
        val accumulated = mutableListOf<DriveFileMetadata>()
        var pageToken: String? = null

        try {
            do {
                val page = driveApi.listFiles(folderId, pageToken)
                accumulated.addAll(page.files)
                pageToken = page.nextPageToken.takeIf { it.isNotBlank() }
            } while (pageToken != null)
        } catch (apiEx: DriveApiException) {
            if (apiEx.statusCode == 404) {
                tokenStorage.saveDriveFolderId("")
            }
            throw apiEx
        }

        return accumulated
    }

    private suspend fun reconcileRemoteFiles(remoteFiles: List<DriveFileMetadata>) {
        val seenRemoteNoteFileIds = mutableSetOf<String>()
        val notesToDownload = mutableListOf<DriveFileMetadata>()

        for (meta in remoteFiles) {
            val isJsonNote = meta.mimeType == JSON_MIME_TYPE ||
                meta.name.endsWith(".json", ignoreCase = true)
            if (!isJsonNote) {
                continue
            }

            seenRemoteNoteFileIds.add(meta.id)
            val localByDriveId = noteDao.getNoteByDriveFileId(meta.id)?.toDomain()

            if (meta.trashed) {
                if (localByDriveId != null && !localByDriveId.dirty) {
                    deleteLocalNoteAndFiles(localByDriveId.id)
                }
                continue
            }

            if (localByDriveId == null || localByDriveId.remoteModifiedTime != meta.modifiedTime) {
                notesToDownload.add(meta)
            }
        }

        val localActive = noteDao.getActiveNotes().map { it.toDomain() }
        for (local in localActive) {
            if (local.driveFileId.isNotBlank() &&
                !local.dirty &&
                local.driveFileId !in seenRemoteNoteFileIds
            ) {
                deleteLocalNoteAndFiles(local.id)
            }
        }

        for (meta in notesToDownload) {
            val rawJson = runCatching {
                driveApi.downloadFile(meta.id).decodeToString()
            }.getOrNull() ?: continue

            val remoteNote = NoteJsonMapper.parseFromDriveJson(
                rawJson = rawJson,
                driveFileId = meta.id,
                remoteModifiedTime = meta.modifiedTime,
                trashed = meta.trashed,
            ) ?: continue

            val localById = noteDao.getNoteById(remoteNote.id)?.toDomain()
            when (resolveConflict(localById, remoteNote, meta)) {
                ConflictResolution.ApplyRemote -> {
                    noteDao.upsertRemoteNote(remoteNote)
                }
                ConflictResolution.DeleteLocal -> {
                    deleteLocalNoteAndFiles(remoteNote.id)
                }
                ConflictResolution.KeepLocal -> {
                    if (localById != null && localById.dirty) {
                        noteDao.enqueueOperation(
                            operation = SyncOperation.UPSERT_NOTE,
                            noteId = localById.id,
                            driveFileId = localById.driveFileId,
                        )
                    }
                }
            }
        }
    }

    private fun resolveConflict(
        localNote: Note?,
        remoteNote: Note,
        remoteMeta: DriveFileMetadata,
    ): ConflictResolution {
        if (localNote == null) {
            return if (remoteMeta.trashed) ConflictResolution.DeleteLocal else ConflictResolution.ApplyRemote
        }

        if (localNote.trashed && !localNote.dirty) {
            return ConflictResolution.DeleteLocal
        }

        val localUpdated = parseIsoUtc(localNote.updatedAt)
        val remoteUpdated = parseIsoUtc(remoteNote.updatedAt.ifBlank { remoteMeta.modifiedTime })

        if (remoteMeta.trashed) {
            if (localNote.dirty && localUpdated != null && remoteUpdated != null && localUpdated.isAfter(remoteUpdated)) {
                return ConflictResolution.KeepLocal
            }
            return ConflictResolution.DeleteLocal
        }

        if (localNote.dirty) {
            if (localUpdated != null && remoteUpdated != null && !localUpdated.isBefore(remoteUpdated)) {
                return ConflictResolution.KeepLocal
            }
            return ConflictResolution.ApplyRemote
        }

        if (remoteUpdated == null || localNote.remoteModifiedTime != remoteMeta.modifiedTime) {
            return ConflictResolution.ApplyRemote
        }

        return ConflictResolution.KeepLocal
    }

    private suspend fun downloadMissingImages() {
        val missingAttachments = mutableListOf<NoteAttachment>()
        for (entry in noteDao.getActiveNotes()) {
            val note = entry.toDomain()
            for (att in note.attachments) {
                val existsLocally = att.localPath.isNotBlank() && File(att.localPath).exists()
                if (!att.trashed && att.driveFileId.isNotBlank() && !existsLocally) {
                    missingAttachments.add(att)
                }
            }
        }

        for (att in missingAttachments) {
            val bytes = runCatching { driveApi.downloadFile(att.driveFileId) }.getOrNull() ?: continue
            if (bytes.isEmpty()) continue

            val safeName = File(att.fileName).name
            if (safeName.isBlank()) continue

            val destFile = imageCache.fileForAttachment(safeName)
            val saved = withContext(Dispatchers.IO) {
                runCatching {
                    destFile.writeBytes(bytes)
                    true
                }.getOrDefault(false)
            }
            if (saved) {
                noteDao.updateAttachmentLocalPath(att.id, destFile.absolutePath)
            }
        }
    }

    private suspend fun deleteLocalNoteAndFiles(noteId: String) {
        val existing = noteDao.getNoteById(noteId)
        existing?.attachments?.forEach { att ->
            if (att.localPath.isNotBlank()) {
                imageCache.deleteFile(att.localPath)
            }
        }
        noteDao.deleteNoteRow(noteId)
    }

    private fun parseIsoUtc(iso: String): Instant? {
        if (iso.isBlank()) return null
        return runCatching { Instant.parse(iso) }.getOrNull()
            ?: runCatching { OffsetDateTime.parse(iso).toInstant() }.getOrNull()
    }

    companion object {
        private const val DRIVE_FOLDER_NAME = "U-notes"
        private const val JSON_MIME_TYPE = "application/json"

        @Volatile
        private var instance: SyncEngine? = null

        fun getInstance(context: Context): SyncEngine {
            return instance ?: synchronized(this) {
                instance ?: run {
                    val appContext = context.applicationContext
                    val db = UNotesDatabase.getInstance(appContext)
                    val authManager = AuthManager.getInstance(appContext)
                    SyncEngine(
                        context = appContext,
                        noteDao = db.noteDao(),
                        imageCache = ImageCache(appContext),
                        authManager = authManager,
                        driveApi = GoogleDriveApi(authManager),
                    ).also { instance = it }
                }
            }
        }
    }
}
