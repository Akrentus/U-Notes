package com.unotes.android.domain.model

import kotlinx.serialization.Serializable
import java.time.Instant
import java.time.format.DateTimeFormatter

object NotePalette {
    const val DEFAULT_COLOR = "#FFF59D"

    val colors = listOf(
        "#FFF59D", // Lemon
        "#C8E6C9", // Mint
        "#BBDEFB", // Sky
        "#E1BEE7", // Lavender
        "#FFCCBC", // Peach
        "#F8BBD0", // Rose
        "#CFD8DC", // Slate
    )
}

object SyncStatus {
    const val SYNCED = "synced"
    const val PENDING = "pending"
    const val ERROR = "error"
    const val LOCAL = "local"
}

object SyncOperation {
    const val UPLOAD_IMAGE = "UPLOAD_IMAGE"
    const val UPSERT_NOTE = "UPSERT_NOTE"
    const val TRASH_IMAGE = "TRASH_IMAGE"
    const val TRASH_NOTE = "TRASH_NOTE"
}

data class NoteAttachment(
    val id: String,
    val noteId: String,
    val driveFileId: String = "",
    val fileName: String,
    val mimeType: String,
    val localPath: String = "",
    val sortOrder: Int = 0,
    val dirty: Boolean = false,
    val trashed: Boolean = false,
)

data class Note(
    val id: String,
    val driveFileId: String = "",
    val title: String = "",
    val content: String = "",
    val color: String = NotePalette.DEFAULT_COLOR,
    val createdAt: String = currentUtcIso(),
    val updatedAt: String = currentUtcIso(),
    val remoteModifiedTime: String = "",
    val trashed: Boolean = false,
    val dirty: Boolean = false,
    val syncStatus: String = SyncStatus.SYNCED,
    val attachments: List<NoteAttachment> = emptyList(),
) {
    val previewImagePath: String
        get() = attachments.firstOrNull { !it.trashed && it.localPath.isNotBlank() }?.localPath.orEmpty()
}

data class SyncQueueEntry(
    val seqId: Long = 0,
    val operation: String,
    val noteId: String,
    val attachmentId: String = "",
    val driveFileId: String = "",
    val createdAt: String = currentUtcIso(),
    val retryCount: Int = 0,
)

@Serializable
data class DriveNoteImageDto(
    val id: String,
    val driveFileId: String = "",
    val fileName: String,
    val mimeType: String = "image/jpeg",
)

@Serializable
data class DriveNoteDto(
    val schemaVersion: Int = 1,
    val id: String,
    val title: String = "",
    val content: String = "",
    val color: String = NotePalette.DEFAULT_COLOR,
    val createdAt: String = "",
    val updatedAt: String = "",
    val images: List<DriveNoteImageDto> = emptyList(),
)

fun currentUtcIso(): String = DateTimeFormatter.ISO_INSTANT.format(Instant.now())

fun mimeTypeForFileName(fileName: String): String {
    val lower = fileName.lowercase()
    return when {
        lower.endsWith(".png") -> "image/png"
        lower.endsWith(".webp") -> "image/webp"
        lower.endsWith(".gif") -> "image/gif"
        else -> "image/jpeg"
    }
}
