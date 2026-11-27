package com.unotes.android.ui.viewmodel

import android.app.Application
import android.content.Intent
import android.net.Uri
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.unotes.android.data.auth.AuthManager
import com.unotes.android.data.auth.AuthStateSnapshot
import com.unotes.android.data.local.ImageCache
import com.unotes.android.data.local.UNotesDatabase
import com.unotes.android.data.local.toDomain
import com.unotes.android.data.sync.SyncEngine
import com.unotes.android.data.sync.SyncStateSnapshot
import com.unotes.android.data.sync.SyncWorker
import com.unotes.android.domain.model.Note
import com.unotes.android.domain.model.NoteAttachment
import com.unotes.android.domain.model.NotePalette
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharingStarted
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.stateIn
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

data class NotesUiState(
    val notes: List<Note> = emptyList(),
    val auth: AuthStateSnapshot = AuthStateSnapshot(isAuthenticated = false),
    val sync: SyncStateSnapshot = SyncStateSnapshot(),
    val authError: String? = null,
    val isAuthenticating: Boolean = false,
)

class NotesViewModel(application: Application) : AndroidViewModel(application) {

    private val appContext = application.applicationContext
    private val noteDao = UNotesDatabase.getInstance(appContext).noteDao()
    private val imageCache = ImageCache(appContext)
    private val authManager = AuthManager.getInstance(appContext)
    private val syncEngine = SyncEngine.getInstance(appContext)

    private val _authError = MutableStateFlow<String?>(null)
    private val _isAuthenticating = MutableStateFlow(false)
    private var debounceSyncJob: Job? = null

    val uiState: StateFlow<NotesUiState> = combine(
        noteDao.observeActiveNotes(),
        authManager.authState,
        syncEngine.syncState,
        _authError,
        _isAuthenticating,
    ) { noteEntities, authSnapshot, syncSnapshot, authErr, authenticating ->
        NotesUiState(
            notes = noteEntities.map { it.toDomain() },
            auth = authSnapshot,
            sync = syncSnapshot,
            authError = authErr,
            isAuthenticating = authenticating,
        )
    }.stateIn(
        scope = viewModelScope,
        started = SharingStarted.WhileSubscribed(5_000L),
        initialValue = NotesUiState(
            auth = authManager.authState.value,
            sync = syncEngine.syncState.value,
        ),
    )

    init {
        if (authManager.isAuthenticated()) {
            SyncWorker.schedulePeriodicSync(appContext)
            syncNow()
        }
    }

    fun createGoogleSignInIntent(): Intent? {
        _authError.value = null
        return runCatching {
            authManager.createAuthorizationIntent()
        }.onSuccess {
            _isAuthenticating.value = true
        }.onFailure { err ->
            _isAuthenticating.value = false
            _authError.value = err.message ?: "Unable to start Google Sign-In"
        }.getOrNull()
    }

    fun handleGoogleSignInResult(data: Intent?) {
        viewModelScope.launch {
            val result = authManager.handleAuthorizationResult(data)
            _isAuthenticating.value = false
            result.onSuccess {
                _authError.value = null
                SyncWorker.schedulePeriodicSync(appContext)
                syncEngine.syncNow()
            }.onFailure { err ->
                _authError.value = err.message ?: "Google Sign-In failed"
            }
        }
    }

    fun clearAuthError() {
        _authError.value = null
    }

    fun syncNow() {
        if (!authManager.isAuthenticated()) return
        viewModelScope.launch {
            syncEngine.syncNow()
        }
    }

    fun signOut() {
        viewModelScope.launch {
            debounceSyncJob?.cancel()
            SyncWorker.cancelAll(appContext)
            authManager.signOut()
            noteDao.resetDriveLinksForLogout()
            _authError.value = null
        }
    }

    suspend fun getNoteById(noteId: String): Note? = noteDao.getNoteById(noteId)?.toDomain()

    suspend fun importImages(noteId: String, uris: List<Uri>): List<NoteAttachment> =
        withContext(Dispatchers.IO) {
            uris.mapNotNull { uri -> imageCache.importFromUri(noteId, uri) }
        }

    fun discardUnsavedImages(attachments: List<NoteAttachment>) {
        if (attachments.isEmpty()) return
        viewModelScope.launch(Dispatchers.IO) {
            attachments.forEach { imageCache.deleteFile(it.localPath) }
        }
    }

    fun saveNote(
        noteId: String,
        title: String,
        content: String,
        color: String,
        attachments: List<NoteAttachment>,
        removedAttachments: List<NoteAttachment>,
    ) {
        viewModelScope.launch {
            removedAttachments.forEach { removed ->
                noteDao.removeAttachment(noteId, removed.id, queueSync = true)
                withContext(Dispatchers.IO) {
                    imageCache.deleteFile(removed.localPath)
                }
            }

            val existing = noteDao.getNoteById(noteId)?.toDomain()
            val noteToSave = (existing ?: Note(id = noteId)).copy(
                id = noteId,
                title = title,
                content = content,
                color = color.ifBlank { NotePalette.DEFAULT_COLOR },
                attachments = attachments,
            )
            noteDao.saveLocalNote(noteToSave, queueSync = true)
            scheduleDebouncedSync()
        }
    }

    fun trashNote(noteId: String) {
        viewModelScope.launch {
            noteDao.markNoteTrashed(noteId, queueSync = true)
            scheduleDebouncedSync()
        }
    }

    private fun scheduleDebouncedSync() {
        if (!authManager.isAuthenticated()) return
        debounceSyncJob?.cancel()
        debounceSyncJob = viewModelScope.launch {
            delay(DEBOUNCE_SYNC_DELAY_MS)
            syncEngine.syncNow()
        }
    }

    companion object {
        private const val DEBOUNCE_SYNC_DELAY_MS = 1_500L
    }
}
