package com.unotes.android.data.local

import android.content.Context
import android.net.Uri
import android.webkit.MimeTypeMap
import com.unotes.android.domain.model.NoteAttachment
import com.unotes.android.domain.model.mimeTypeForFileName
import java.io.File
import java.util.UUID

class ImageCache(context: Context) {

    private val appContext = context.applicationContext
    val imagesDir: File = File(appContext.filesDir, "images").apply { mkdirs() }

    fun importFromUri(noteId: String, sourceUri: Uri): NoteAttachment? {
        val ext = resolveExtension(sourceUri)
        val attId = UUID.randomUUID().toString()
        val fileName = "img_${attId}.$ext"
        val destFile = File(imagesDir, fileName)

        val copied = runCatching {
            appContext.contentResolver.openInputStream(sourceUri)?.use { input ->
                destFile.outputStream().use { output ->
                    input.copyTo(output)
                }
                true
            } ?: false
        }.getOrDefault(false)

        if (!copied) {
            destFile.delete()
            return null
        }

        return NoteAttachment(
            id = attId,
            noteId = noteId,
            fileName = fileName,
            mimeType = mimeTypeForFileName(fileName),
            localPath = destFile.absolutePath,
            dirty = true,
            trashed = false,
        )
    }

    fun fileForAttachment(fileName: String): File = File(imagesDir, fileName)

    fun deleteFile(localPath: String) {
        if (localPath.isNotBlank()) {
            runCatching { File(localPath).delete() }
        }
    }

    private fun resolveExtension(uri: Uri): String {
        val mime = appContext.contentResolver.getType(uri)
        val fromMime = mime?.let { MimeTypeMap.getSingleton().getExtensionFromMimeType(it) }
        if (!fromMime.isNullOrBlank()) {
            return fromMime.lowercase()
        }
        val pathExt = uri.lastPathSegment
            ?.substringAfterLast('.', "")
            ?.lowercase()
            .orEmpty()
        return pathExt.takeIf { it.isNotBlank() && it.length <= 5 } ?: "jpg"
    }
}
