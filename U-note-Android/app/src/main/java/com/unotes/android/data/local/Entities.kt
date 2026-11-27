package com.unotes.android.data.local

import androidx.room.ColumnInfo
import androidx.room.Embedded
import androidx.room.Entity
import androidx.room.ForeignKey
import androidx.room.Index
import androidx.room.PrimaryKey
import androidx.room.Relation
import com.unotes.android.domain.model.Note
import com.unotes.android.domain.model.NoteAttachment
import com.unotes.android.domain.model.NotePalette
import com.unotes.android.domain.model.SyncQueueEntry
import com.unotes.android.domain.model.SyncStatus

@Entity(tableName = "notes")
data class NoteEntity(
    @PrimaryKey
    @ColumnInfo(name = "id")
    val id: String,
    @ColumnInfo(name = "drive_file_id")
    val driveFileId: String = "",
    @ColumnInfo(name = "title")
    val title: String = "",
    @ColumnInfo(name = "content")
    val content: String = "",
    @ColumnInfo(name = "color")
    val color: String = NotePalette.DEFAULT_COLOR,
    @ColumnInfo(name = "created_at")
    val createdAt: String,
    @ColumnInfo(name = "updated_at")
    val updatedAt: String,
    @ColumnInfo(name = "remote_modified_time")
    val remoteModifiedTime: String = "",
    @ColumnInfo(name = "trashed")
    val trashed: Boolean = false,
    @ColumnInfo(name = "dirty")
    val dirty: Boolean = false,
    @ColumnInfo(name = "sync_status")
    val syncStatus: String = SyncStatus.SYNCED,
)

@Entity(
    tableName = "attachments",
    foreignKeys = [
        ForeignKey(
            entity = NoteEntity::class,
            parentColumns = ["id"],
            childColumns = ["note_id"],
            onDelete = ForeignKey.CASCADE,
        ),
    ],
    indices = [Index(value = ["note_id"])],
)
data class AttachmentEntity(
    @PrimaryKey
    @ColumnInfo(name = "id")
    val id: String,
    @ColumnInfo(name = "note_id")
    val noteId: String,
    @ColumnInfo(name = "drive_file_id")
    val driveFileId: String = "",
    @ColumnInfo(name = "file_name")
    val fileName: String,
    @ColumnInfo(name = "mime_type")
    val mimeType: String,
    @ColumnInfo(name = "local_path")
    val localPath: String = "",
    @ColumnInfo(name = "sort_order")
    val sortOrder: Int = 0,
    @ColumnInfo(name = "dirty")
    val dirty: Boolean = false,
    @ColumnInfo(name = "trashed")
    val trashed: Boolean = false,
)

@Entity(tableName = "sync_queue")
data class SyncQueueEntity(
    @PrimaryKey(autoGenerate = true)
    @ColumnInfo(name = "seq_id")
    val seqId: Long = 0,
    @ColumnInfo(name = "operation")
    val operation: String,
    @ColumnInfo(name = "note_id")
    val noteId: String,
    @ColumnInfo(name = "attachment_id")
    val attachmentId: String = "",
    @ColumnInfo(name = "drive_file_id")
    val driveFileId: String = "",
    @ColumnInfo(name = "created_at")
    val createdAt: String,
    @ColumnInfo(name = "retry_count")
    val retryCount: Int = 0,
)

data class NoteWithAttachments(
    @Embedded
    val note: NoteEntity,
    @Relation(
        parentColumn = "id",
        entityColumn = "note_id",
    )
    val attachments: List<AttachmentEntity>,
)

fun AttachmentEntity.toDomain(): NoteAttachment = NoteAttachment(
    id = id,
    noteId = noteId,
    driveFileId = driveFileId,
    fileName = fileName,
    mimeType = mimeType,
    localPath = localPath,
    sortOrder = sortOrder,
    dirty = dirty,
    trashed = trashed,
)

fun NoteAttachment.toEntity(): AttachmentEntity = AttachmentEntity(
    id = id,
    noteId = noteId,
    driveFileId = driveFileId,
    fileName = fileName,
    mimeType = mimeType,
    localPath = localPath,
    sortOrder = sortOrder,
    dirty = dirty,
    trashed = trashed,
)

fun NoteWithAttachments.toDomain(includeTrashedAttachments: Boolean = false): Note = Note(
    id = note.id,
    driveFileId = note.driveFileId,
    title = note.title,
    content = note.content,
    color = note.color,
    createdAt = note.createdAt,
    updatedAt = note.updatedAt,
    remoteModifiedTime = note.remoteModifiedTime,
    trashed = note.trashed,
    dirty = note.dirty,
    syncStatus = note.syncStatus,
    attachments = attachments
        .filter { includeTrashedAttachments || !it.trashed }
        .sortedWith(compareBy<AttachmentEntity> { it.sortOrder }.thenBy { it.id })
        .map { it.toDomain() },
)

fun Note.toEntity(): NoteEntity = NoteEntity(
    id = id,
    driveFileId = driveFileId,
    title = title,
    content = content,
    color = color,
    createdAt = createdAt,
    updatedAt = updatedAt,
    remoteModifiedTime = remoteModifiedTime,
    trashed = trashed,
    dirty = dirty,
    syncStatus = syncStatus,
)

fun SyncQueueEntity.toDomain(): SyncQueueEntry = SyncQueueEntry(
    seqId = seqId,
    operation = operation,
    noteId = noteId,
    attachmentId = attachmentId,
    driveFileId = driveFileId,
    createdAt = createdAt,
    retryCount = retryCount,
)
