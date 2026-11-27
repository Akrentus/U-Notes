import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents3
import org.kde.unotes.private as UNotesPrivate

ColumnLayout {
    id: editorRoot
    spacing: Kirigami.Units.smallSpacing

    property bool isNewNote: true
    property string noteId: ""
    property bool allowPopOut: true

    property string selectedColor: "#FFF59D"
    property var stagedImageUrls: []
    property var existingImages: []

    readonly property var paletteColors: [
        "#FFF59D", // Lemon
        "#C8E6C9", // Mint
        "#BBDEFB", // Sky
        "#E1BEE7", // Lavender
        "#FFCCBC", // Peach
        "#F8BBD0", // Rose
        "#CFD8DC"  // Slate
    ]

    signal finished()
    signal popOutRequested(string currentNoteId)

    Component.onCompleted: loadNote()

    function loadNote() {
        if (isNewNote || noteId === "") {
            titleField.text = "";
            contentArea.text = "";
            selectedColor = "#FFF59D";
            stagedImageUrls = [];
            existingImages = [];
            return;
        }
        const data = UNotesPrivate.BackendFacade.getNote(noteId);
        if (!data || !data.id) {
            finished();
            return;
        }
        titleField.text = data.title || "";
        contentArea.text = data.content || "";
        selectedColor = data.color || "#FFF59D";
        existingImages = data.images || [];
        stagedImageUrls = [];
    }

    function saveCurrentNote() {
        if (isNewNote || noteId === "") {
            const newId = UNotesPrivate.BackendFacade.createNote(
                titleField.text,
                contentArea.text,
                selectedColor,
                stagedImageUrls
            );
            if (newId !== "") {
                noteId = newId;
                isNewNote = false;
                loadNote();
            }
        } else {
            UNotesPrivate.BackendFacade.updateNote(
                noteId,
                titleField.text,
                contentArea.text,
                selectedColor
            );
        }
    }

    // Toolbar
    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents3.ToolButton {
            icon.name: "go-previous"
            text: i18n("Back")
            onClicked: editorRoot.finished()
        }

        Item { Layout.fillWidth: true }

        PlasmaComponents3.ToolButton {
            visible: editorRoot.allowPopOut
            icon.name: "window-new"
            onClicked: {
                if (isNewNote && (titleField.text !== "" || contentArea.text !== "" || stagedImageUrls.length > 0)) {
                    saveCurrentNote();
                } else if (!isNewNote) {
                    saveCurrentNote();
                }
                editorRoot.popOutRequested(editorRoot.noteId);
            }
            PlasmaComponents3.ToolTip.visible: hovered
            PlasmaComponents3.ToolTip.text: i18n("Open in separate Wayland window")
        }

        PlasmaComponents3.ToolButton {
            visible: !editorRoot.isNewNote && editorRoot.noteId !== ""
            icon.name: "edit-delete"
            icon.color: Kirigami.Theme.negativeTextColor
            onClicked: deleteConfirmDialog.open()
            PlasmaComponents3.ToolTip.visible: hovered
            PlasmaComponents3.ToolTip.text: i18n("Move note to Trash")
        }

        PlasmaComponents3.Button {
            icon.name: "document-save"
            text: i18n("Save")
            highlighted: true
            onClicked: {
                saveCurrentNote();
                editorRoot.finished();
            }
        }
    }

    // Color picker strip
    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents3.Label {
            text: i18n("Color:")
            opacity: 0.75
        }

        Repeater {
            model: editorRoot.paletteColors
            delegate: Rectangle {
                width: Math.round(Kirigami.Units.gridUnit * 1.35)
                height: width
                radius: width / 2
                color: modelData
                border.width: editorRoot.selectedColor === modelData ? 3 : 1
                border.color: editorRoot.selectedColor === modelData
                    ? Kirigami.Theme.highlightColor
                    : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.3)

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: editorRoot.selectedColor = modelData
                }
            }
        }

        Item { Layout.fillWidth: true }
    }

    // Title
    PlasmaComponents3.TextField {
        id: titleField
        Layout.fillWidth: true
        placeholderText: i18n("Note title...")
        font.bold: true
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.1
    }

    // Body
    PlasmaComponents3.ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true

        PlasmaComponents3.TextArea {
            id: contentArea
            placeholderText: i18n("Write your note here...")
            wrapMode: TextEdit.Wrap
            selectByMouse: true
        }
    }

    // Attached images strip
    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        PlasmaComponents3.Button {
            icon.name: "insert-image"
            text: i18n("Add Image")
            onClicked: imageFileDialog.open()
        }

        ListView {
            id: imagesStrip
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? Kirigami.Units.gridUnit * 4.2 : 0
            visible: count > 0
            orientation: ListView.Horizontal
            spacing: Kirigami.Units.smallSpacing
            clip: true

            model: editorRoot.isNewNote ? editorRoot.stagedImageUrls : editorRoot.existingImages

            delegate: Rectangle {
                width: Kirigami.Units.gridUnit * 4.2
                height: Kirigami.Units.gridUnit * 4.2
                radius: Kirigami.Units.smallSpacing
                clip: true
                border.width: 1
                border.color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.25)

                Image {
                    anchors.fill: parent
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    source: {
                        if (editorRoot.isNewNote) {
                            return modelData;
                        }
                        return modelData.localPath ? Qt.resolvedUrl("file://" + modelData.localPath) : "";
                    }
                }

                PlasmaComponents3.ToolButton {
                    anchors.top: parent.top
                    anchors.right: parent.right
                    implicitWidth: Kirigami.Units.iconSizes.smallMedium
                    implicitHeight: Kirigami.Units.iconSizes.smallMedium
                    icon.name: "window-close"
                    onClicked: {
                        if (editorRoot.isNewNote) {
                            const next = editorRoot.stagedImageUrls.slice();
                            next.splice(index, 1);
                            editorRoot.stagedImageUrls = next;
                        } else {
                            UNotesPrivate.BackendFacade.removeImageFromNote(editorRoot.noteId, modelData.id);
                            editorRoot.loadNote();
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: imageFileDialog
        title: i18n("Attach Images")
        fileMode: FileDialog.OpenFiles
        nameFilters: [i18n("Images (*.png *.jpg *.jpeg *.webp *.gif)")]
        onAccepted: {
            if (editorRoot.isNewNote || editorRoot.noteId === "") {
                const next = editorRoot.stagedImageUrls.slice();
                for (let i = 0; i < selectedFiles.length; ++i) {
                    next.push(selectedFiles[i]);
                }
                editorRoot.stagedImageUrls = next;
            } else {
                for (let i = 0; i < selectedFiles.length; ++i) {
                    UNotesPrivate.BackendFacade.attachImageToNote(editorRoot.noteId, selectedFiles[i]);
                }
                editorRoot.loadNote();
            }
        }
    }

    PlasmaComponents3.Dialog {
        id: deleteConfirmDialog
        title: i18n("Move Note to Trash?")
        modal: true
        anchors.centerIn: parent
        standardButtons: PlasmaComponents3.Dialog.Yes | PlasmaComponents3.Dialog.No

        PlasmaComponents3.Label {
            text: i18n("This note and its images will be moved to Google Drive Trash.")
        }

        onAccepted: {
            UNotesPrivate.BackendFacade.deleteNote(editorRoot.noteId);
            editorRoot.finished();
        }
    }
}
