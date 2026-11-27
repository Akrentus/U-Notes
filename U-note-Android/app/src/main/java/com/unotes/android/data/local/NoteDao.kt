package com.unotes.android.data.local

import androidx.room.Dao
import androidx.room.Insert
import androidx.room.OnConflictStrategy
import androidx.room.Query
import androidx.room.Transaction
import com.unotes.android.domain.model.Note
import com.unotes.android.domain.model.SyncOperation
import com.unotes.android.domain.model.SyncStatus
import com.unotes.android.domain.model.currentUtcIso
import kotlinx.coroutines.flow.Flow
import java.util.UUID

@Dao
interface NoteDao {

    @Transaction
    @Query("SELECT * FROM notes WHERE trashed = 0 ORDER BY updated_at DESC")
    fun observeActiveNotes(): Flow<List<NoteWithAttachments>>

    @Transaction
    @Query("SELECT * FROM notes WHERE trashed = 0 ORDER BY updated_at DESC")
    suspend fun getActiveNotes(): List<NoteWithAttachments>

    @Transaction
    @Query("SELECT * FROM notes WHERE id = :noteId LIMIT 1")
    suspend fun getNoteById(noteId: String): NoteWithAttachments?

    @Transaction
    @Query("SELECT * FROM notes WHERE drive_file_id = :driveFileId LIMIT 1")
    suspend fun getNoteByDriveFileId(driveFileId: String): NoteWithAttachments?

    @Query("SELECT * FROM attachments WHERE id = :attachmentId LIMIT 1")
    suspend fun getAttachmentById(attachmentId: String): AttachmentEntity?

    @Query("SELECT * FROM attachments WHERE note_id = :noteId ORDER BY sort_order ASC, id ASC")
    suspend fun getAttachmentsForNote(noteId: String): List<AttachmentEntity>

    @Insert(onConflict = OnConflictStrategy.REPLACE)
    suspend fun upsertNote(note: NoteEntity)

    @Insert(onConflict = OnConflictStrategy.REPLACE)
    suspend fun upsertAttachment(attachment: AttachmentEntity)

    @Query("UPDATE notes SET trashed = 1, dirty = :dirty, updated_at = :updatedAt, sync_status = :status WHERE id = :noteId")
    suspend fun markNoteRowTrashed(noteId: String, dirty: Boolean, updatedAt: String, status: String)

    @Query("UPDATE attachments SET trashed = 1 WHERE note_id = :noteId")
    suspend fun markAllAttachmentsTrashedForNote(noteId: String)

    @Query("UPDATE attachments SET trashed = 1, dirty = :dirty WHERE id = :attachmentId")
    suspend fun markAttachmentTrashed(attachmentId: String, dirty: Boolean)

    @Query("DELETE FROM notes WHERE id = :noteId")
    suspend fun deleteNoteRow(noteId: String)

    @Query("UPDATE attachments SET local_path = :localPath WHERE id = :attachmentId")
    suspend fun updateAttachmentLocalPath(attachmentId: String, localPath: String)

    @Query("UPDATE attachments SET drive_file_id = :driveFileId, dirty = 0 WHERE id = :attachmentId")
    suspend fun setAttachmentDriveFileId(attachmentId: String, driveFileId: String)

    @Query(
        "UPDATE notes SET drive_file_id = :driveFileId, remote_modified_time = :remoteModifiedTime, " +
            "dirty = 0, sync_status = 'synced' WHERE id = :noteId",
    )
    suspend fun setNoteSyncCompleted(noteId: String, driveFileId: String, remoteModifiedTime: String)

    @Query("UPDATE notes SET sync_status = 'error' WHERE id = :noteId")
    suspend fun setNoteSyncError(noteId: String)

    @Query("DELETE FROM sync_queue WHERE operation = :operation AND note_id = :noteId AND attachment_id = :attachmentId")
    suspend fun deleteMatchingQueueEntries(operation: String, noteId: String, attachmentId: String)

    @Insert
    suspend fun insertQueueEntry(entry: SyncQueueEntity)

    @Query(
        "SELECT * FROM sync_queue " +
            "ORDER BY CASE operation " +
            "  WHEN 'UPLOAD_IMAGE' THEN 1 " +
            "  WHEN 'UPSERT_NOTE' THEN 2 " +
            "  WHEN 'TRASH_IMAGE' THEN 3 " +
            "  WHEN 'TRASH_NOTE' THEN 4 " +
            "  ELSE 5 END, seq_id ASC",
    )
    suspend fun pendingOperations(): List<SyncQueueEntity>

    @Query("DELETE FROM sync_queue WHERE seq_id = :seqId")
    suspend fun removeQueueEntry(seqId: Long)

    @Query("UPDATE sync_queue SET retry_count = retry_count + 1 WHERE seq_id = :seqId")
    suspend fun incrementRetryCount(seqId: Long)

    @Query("DELETE FROM sync_queue")
    suspend fun clearSyncQueue()

    @Query("UPDATE notes SET drive_file_id = '', remote_modified_time = '', dirty = 1, sync_status = 'local'")
    suspend fun clearNoteDriveLinks()

    @Query("UPDATE attachments SET drive_file_id = '', dirty = 1")
    suspend fun clearAttachmentDriveLinks()

    @Transaction
    suspend fun enqueueOperation(
        operation: String,
        noteId: String,
        attachmentId: String = "",
        driveFileId: String = "",
    ) {
        deleteMatchingQueueEntries(operation, noteId, attachmentId)
        insertQueueEntry(
            SyncQueueEntity(
                operation = operation,
                noteId = noteId,
                attachmentId = attachmentId,
                driveFileId = driveFileId,
                createdAt = currentUtcIso(),
                retryCount = 0,
            ),
        )
    }

    @Transaction
    suspend fun saveLocalNote(note: Note, queueSync: Boolean = true): Note {
        val now = currentUtcIso()
        val noteId = note.id.ifBlank { UUID.randomUUID().toString() }
        val existing = getNoteById(noteId)?.note
        val createdAt = note.createdAt.ifBlank { existing?.createdAt ?: now }
        val driveFileId = note.driveFileId.ifBlank { existing?.driveFileId.orEmpty() }
        val remoteModifiedTime = note.remoteModifiedTime.ifBlank { existing?.remoteModifiedTime.orEmpty() }

        val updatedNote = note.copy(
            id = noteId,
            driveFileId = driveFileId,
            createdAt = createdAt,
            updatedAt = now,
            remoteModifiedTime = remoteModifiedTime,
            dirty = true,
            syncStatus = SyncStatus.PENDING,
        )
        upsertNote(updatedNote.toEntity())

        val normalizedAttachments = updatedNote.attachments.mapIndexed { index, att ->
            val existingAtt = getAttachmentById(att.id)
            att.copy(
                noteId = noteId,
                driveFileId = att.driveFileId.ifBlank { existingAtt?.driveFileId.orEmpty() },
                localPath = att.localPath.ifBlank { existingAtt?.localPath.orEmpty() },
                sortOrder = index,
            )
        }

        normalizedAttachments.forEach { att ->
            upsertAttachment(att.toEntity())
            if (queueSync && !att.trashed && att.driveFileId.isBlank()) {
                enqueueOperation(SyncOperation.UPLOAD_IMAGE, noteId, att.id)
            }
        }

        if (queueSync) {
            enqueueOperation(SyncOperation.UPSERT_NOTE, noteId)
        }

        return updatedNote.copy(attachments = normalizedAttachments)
    }

    @Transaction
    suspend fun upsertRemoteNote(remoteNote: Note) {
        val existing = getNoteById(remoteNote.id)
        val existingAttById = existing?.attachments?.associateBy { it.id }.orEmpty()

        upsertNote(remoteNote.toEntity())

        val remoteIds = remoteNote.attachments.map { it.id }.toSet()
        existing?.attachments.orEmpty()
            .filter { it.id !in remoteIds && !it.trashed }
            .forEach { markAttachmentTrashed(it.id, dirty = false) }

        remoteNote.attachments.forEachIndexed { index, att ->
            val localPath = att.localPath.ifBlank { existingAttById[att.id]?.localPath.orEmpty() }
            upsertAttachment(
                att.copy(
                    noteId = remoteNote.id,
                    localPath = localPath,
                    sortOrder = index,
                    dirty = false,
                    trashed = remoteNote.trashed,
                ).toEntity(),
            )
        }
    }

    @Transaction
    suspend fun markNoteTrashed(noteId: String, queueSync: Boolean = true): Boolean {
        val existing = getNoteById(noteId) ?: return false
        markNoteRowTrashed(
            noteId = noteId,
            dirty = queueSync,
            updatedAt = currentUtcIso(),
            status = if (queueSync) SyncStatus.PENDING else SyncStatus.SYNCED,
        )
        markAllAttachmentsTrashedForNote(noteId)

        if (queueSync) {
            existing.attachments
                .filter { !it.trashed && it.driveFileId.isNotBlank() }
                .forEach { att ->
                    enqueueOperation(SyncOperation.TRASH_IMAGE, noteId, att.id, att.driveFileId)
                }
            if (existing.note.driveFileId.isNotBlank()) {
                enqueueOperation(SyncOperation.TRASH_NOTE, noteId, "", existing.note.driveFileId)
            }
        }
        return true
    }

    @Transaction
    suspend fun removeAttachment(noteId: String, attachmentId: String, queueSync: Boolean = true): Boolean {
        val existing = getAttachmentById(attachmentId) ?: return false
        if (existing.noteId != noteId) return false

        markAttachmentTrashed(attachmentId, dirty = queueSync)
        if (queueSync && existing.driveFileId.isNotBlank()) {
            enqueueOperation(SyncOperation.TRASH_IMAGE, noteId, attachmentId, existing.driveFileId)
        }
        return true
    }

    @Transaction
    suspend fun resetDriveLinksForLogout() {
        clearSyncQueue()
        clearNoteDriveLinks()
        clearAttachmentDriveLinks()
    }
}
