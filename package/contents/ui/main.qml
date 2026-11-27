import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.components as PlasmaComponents3
import org.kde.plasma.plasmoid
import org.kde.unotes.private as UNotesPrivate
import "NotesStorage.js" as NotesStorage

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.DefaultBackground | PlasmaCore.Types.ConfigurableBackground
    preferredRepresentation: Plasmoid.formFactor === PlasmaCore.Types.Planar ? fullRepresentation : null
    Plasmoid.status: (Plasmoid.configuration.hideIconUnlessEditing && !root.isEditing)
        ? PlasmaCore.Types.HiddenStatus
        : PlasmaCore.Types.ActiveStatus

    readonly property bool isEditing: Boolean(Plasmoid.containment && Plasmoid.containment.corona && Plasmoid.containment.corona.editMode)
    readonly property bool isAuthenticated: UNotesPrivate.BackendFacade.auth.isAuthenticated
    readonly property string userEmail: UNotesPrivate.BackendFacade.auth.userEmail
    readonly property int noteCount: UNotesPrivate.BackendFacade.notesModel.noteCount

    function migrateLegacyLocalNotesOnce() {
        if (NotesStorage.isMigratedToBackend()) {
            return;
        }
        const legacyNotes = NotesStorage.loadNotes();
        if (legacyNotes.length > 0 && UNotesPrivate.BackendFacade.notesModel.noteCount === 0) {
            for (let i = 0; i < legacyNotes.length; i++) {
                const item = legacyNotes[i];
                UNotesPrivate.BackendFacade.createNote(
                    item.title || "",
                    item.content || "",
                    item.color || "#FFF59D",
                    item.images || []
                );
            }
        }
        NotesStorage.markMigratedToBackend();
    }

    Component.onCompleted: migrateLegacyLocalNotesOnce()

    compactRepresentation: PlasmaComponents3.ToolButton {
        id: compactButton
        icon.name: "knotes"
        onClicked: root.expanded = !root.expanded

        PlasmaComponents3.ToolTip.visible: hovered
        PlasmaComponents3.ToolTip.text: i18n("U-Notes (%1 notes)", root.noteCount)

        Rectangle {
            visible: !root.isAuthenticated
            width: Math.round(Kirigami.Units.gridUnit * 0.55)
            height: width
            radius: width / 2
            color: Kirigami.Theme.negativeTextColor
            border.color: Kirigami.Theme.backgroundColor
            border.width: 1
            anchors {
                right: parent.right
                top: parent.top
                margins: Kirigami.Units.smallSpacing
            }
        }
    }

    fullRepresentation: Item {
        id: fullRoot
        implicitWidth: Kirigami.Units.gridUnit * 28
        implicitHeight: Kirigami.Units.gridUnit * 22
        Layout.minimumWidth: Kirigami.Units.gridUnit * 16
        Layout.minimumHeight: Kirigami.Units.gridUnit * 14
        Layout.preferredWidth: Kirigami.Units.gridUnit * 30
        Layout.preferredHeight: Kirigami.Units.gridUnit * 24

        NotesGridView {
            id: gridView
            anchors.fill: parent
            anchors.margins: Kirigami.Units.smallSpacing
            notesModel: UNotesPrivate.BackendFacade.notesModel
            isAuthenticated: root.isAuthenticated
            userEmail: root.userEmail
            isSyncing: UNotesPrivate.BackendFacade.sync.isSyncing
            syncStatusText: UNotesPrivate.BackendFacade.sync.statusText
            errorText: UNotesPrivate.BackendFacade.auth.errorMessage.length > 0
                ? UNotesPrivate.BackendFacade.auth.errorMessage
                : UNotesPrivate.BackendFacade.sync.lastError

            onAddNoteRequested: noteEditor.openForNew()
            onEditNoteRequested: function(noteData) {
                noteEditor.openForNote(noteData);
            }
            onAccountClicked: accountDialog.open()
            onSyncRequested: UNotesPrivate.BackendFacade.syncNow()
        }

        // Smooth overlay editor rendered above the grid
        NoteEditor {
            id: noteEditor
            anchors.fill: parent

            onSaved: function(noteData) {
                if (!noteData.id || noteData.id === "") {
                    UNotesPrivate.BackendFacade.createNote(
                        noteData.title,
                        noteData.content,
                        noteData.color,
                        noteData.newImageUrls || []
                    );
                    return;
                }

                UNotesPrivate.BackendFacade.updateNote(
                    noteData.id,
                    noteData.title,
                    noteData.content,
                    noteData.color
                );

                const removed = noteData.removedAttachmentIds || [];
                for (let i = 0; i < removed.length; i++) {
                    UNotesPrivate.BackendFacade.removeImageFromNote(noteData.id, removed[i]);
                }

                const added = noteData.newImageUrls || [];
                for (let j = 0; j < added.length; j++) {
                    UNotesPrivate.BackendFacade.attachImageToNote(noteData.id, added[j]);
                }
            }

            onDeleted: function(noteId) {
                UNotesPrivate.BackendFacade.deleteNote(noteId);
            }
        }

        AccountDialog {
            id: accountDialog
        }
    }
}
