package com.unotes.android

import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.dynamicDarkColorScheme
import androidx.compose.material3.dynamicLightColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.platform.LocalContext
import com.unotes.android.ui.screens.AccountSheet
import com.unotes.android.ui.screens.NoteEditorScreen
import com.unotes.android.ui.screens.NotesGridScreen
import com.unotes.android.ui.viewmodel.NotesViewModel

class MainActivity : ComponentActivity() {

    private val notesViewModel: NotesViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContent {
            UNotesTheme {
                UNotesApp(viewModel = notesViewModel)
            }
        }
    }
}

@Composable
private fun UNotesTheme(
    darkTheme: Boolean = isSystemInDarkTheme(),
    content: @Composable () -> Unit,
) {
    val context = LocalContext.current
    val colorScheme = when {
        Build.VERSION.SDK_INT >= Build.VERSION_CODES.S -> {
            if (darkTheme) dynamicDarkColorScheme(context) else dynamicLightColorScheme(context)
        }
        darkTheme -> darkColorScheme()
        else -> lightColorScheme()
    }

    MaterialTheme(
        colorScheme = colorScheme,
        content = content,
    )
}

@Composable
private fun UNotesApp(viewModel: NotesViewModel) {
    val state by viewModel.uiState.collectAsState()

    var isEditorOpen by rememberSaveable { mutableStateOf(false) }
    var editingNoteId by rememberSaveable { mutableStateOf<String?>(null) }
    var showAccountSheet by rememberSaveable { mutableStateOf(false) }

    val authLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.StartActivityForResult(),
    ) { result ->
        viewModel.handleGoogleSignInResult(result.data)
    }

    if (isEditorOpen) {
        NoteEditorScreen(
            existingNoteId = editingNoteId,
            loadNote = { id -> viewModel.getNoteById(id) },
            onImportImages = { noteId, uris -> viewModel.importImages(noteId, uris) },
            onDiscardUnsavedImages = { discarded -> viewModel.discardUnsavedImages(discarded) },
            onSave = { noteId, title, content, color, attachments, removedAttachments ->
                viewModel.saveNote(
                    noteId = noteId,
                    title = title,
                    content = content,
                    color = color,
                    attachments = attachments,
                    removedAttachments = removedAttachments,
                )
            },
            onDelete = { noteId -> viewModel.trashNote(noteId) },
            onBack = {
                isEditorOpen = false
                editingNoteId = null
            },
        )
    } else {
        NotesGridScreen(
            state = state,
            onAddNoteClick = {
                editingNoteId = null
                isEditorOpen = true
            },
            onNoteClick = { noteId ->
                editingNoteId = noteId
                isEditorOpen = true
            },
            onSyncClick = { viewModel.syncNow() },
            onAccountClick = { showAccountSheet = true },
        )
    }

    if (showAccountSheet) {
        AccountSheet(
            state = state,
            onDismiss = {
                viewModel.clearAuthError()
                showAccountSheet = false
            },
            onSignInClick = {
                viewModel.createGoogleSignInIntent()?.let { intent ->
                    authLauncher.launch(intent)
                }
            },
            onSyncNowClick = { viewModel.syncNow() },
            onSignOutClick = { viewModel.signOut() },
        )
    }
}
