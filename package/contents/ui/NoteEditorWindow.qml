import QtQuick
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: editorWindow

    property string noteId: ""
    property bool isNewNote: true

    title: i18n("U-Notes Editor")
    width: Kirigami.Units.gridUnit * 28
    height: Kirigami.Units.gridUnit * 24
    minimumWidth: Kirigami.Units.gridUnit * 18
    minimumHeight: Kirigami.Units.gridUnit * 14

    pageStack.initialPage: Kirigami.Page {
        title: editorWindow.isNewNote ? i18n("New Note") : i18n("Edit Note")
        padding: Kirigami.Units.smallSpacing

        NoteEditorView {
            anchors.fill: parent
            noteId: editorWindow.noteId
            isNewNote: editorWindow.isNewNote
            allowPopOut: false
            onFinished: editorWindow.close()
        }
    }
}
