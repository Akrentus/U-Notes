package com.unotes.android.data.local

import com.unotes.android.domain.model.DriveNoteDto
import com.unotes.android.domain.model.DriveNoteImageDto
import com.unotes.android.domain.model.Note
import com.unotes.android.domain.model.NoteAttachment
import com.unotes.android.domain.model.NotePalette
import com.unotes.android.domain.model.SyncStatus
import com.unotes.android.domain.model.mimeTypeForFileName
import kotlinx.serialization.encodeToString
import kotlinx.serialization.json.Json

object NoteJsonMapper {

    private val json = Json {
        ignoreUnknownKeys = true
        encodeDefaults = true
    }

    fun serializeToDriveJson(note: Note): String {
        val dto = DriveNoteDto(
            schemaVersion = 1,
            id = note.id,
            title = note.title,
            content = note.content,
            color = note.color.ifBlank { NotePalette.DEFAULT_COLOR },
            createdAt = note.createdAt,
            updatedAt = note.updatedAt,
            images = note.attachments
                .filter { !it.trashed }
                .map { att ->
                    DriveNoteImageDto(
                        id = att.id,
                        driveFileId = att.driveFileId,
                        fileName = att.fileName,
                        mimeType = att.mimeType,
                    )
                },
        )
        return json.encodeToString(dto)
    }

    fun parseFromDriveJson(
        rawJson: String,
        driveFileId: String,
        remoteModifiedTime: String,
        trashed: Boolean,
    ): Note? {
        val dto = runCatching { json.decodeFromString<DriveNoteDto>(rawJson) }.getOrNull()
            ?: return null
        if (dto.id.isBlank()) {
            return null
        }

        val attachments = dto.images.mapIndexedNotNull { index, img ->
            if (img.id.isBlank() || img.fileName.isBlank()) {
                null
            } else {
                NoteAttachment(
                    id = img.id,
                    noteId = dto.id,
                    driveFileId = img.driveFileId,
                    fileName = img.fileName,
                    mimeType = img.mimeType.ifBlank { mimeTypeForFileName(img.fileName) },
                    sortOrder = index,
                    dirty = false,
                    trashed = false,
                )
            }
        }

        return Note(
            id = dto.id,
            driveFileId = driveFileId,
            title = dto.title,
            content = dto.content,
            color = dto.color.ifBlank { NotePalette.DEFAULT_COLOR },
            createdAt = dto.createdAt.ifBlank { remoteModifiedTime },
            updatedAt = dto.updatedAt.ifBlank { remoteModifiedTime },
            remoteModifiedTime = remoteModifiedTime,
            trashed = trashed,
            dirty = false,
            syncStatus = SyncStatus.SYNCED,
            attachments = attachments,
        )
    }
}
