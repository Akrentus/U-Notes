import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents3

Item {
    id: editorOverlay

    property bool isOpen: false
    property string noteId: ""
    property string createdAt: ""
    property string selectedColor: "#FFF59D"
    property var attachedImages: []
    property var removedAttachmentIds: []

    readonly property var paletteColors: [
        "#FFF59D", // Lemon
        "#C8E6C9", // Mint
        "#BBDEFB", // Sky
        "#E1BEE7", // Lavender
        "#FFCCBC", // Peach
        "#F8BBD0", // Rose
        "#CFD8DC"  // Slate
    ]

    signal saved(var noteData)
    signal cancelled()
    signal deleted(string noteId)

    visible: opacity > 0.01
    opacity: isOpen ? 1.0 : 0.0
    focus: isOpen

    Behavior on opacity {
        NumberAnimation {
            duration: Kirigami.Units.shortDuration
            easing.type: Easing.InOutQuad
        }
    }

    function normalizeInitialImages(images) {
        const out = [];
        if (!images || typeof images.length !== "number") {
            return out;
        }
        for (let i = 0; i < images.length; i++) {
            const item = images[i];
            if (typeof item === "string") {
                if (item !== "") {
                    out.push({ id: "", localPath: item, url: item, isNew: true });
                }
            } else if (item && (item.localPath || item.id)) {
                out.push({
                    id: item.id || "",
                    localPath: item.localPath || "",
                    url: "",
                    isNew: false
                });
            }
        }
        return out;
    }

    function openForNew() {
        noteId = "";
        createdAt = "";
        selectedColor = "#FFF59D";
        attachedImages = [];
        removedAttachmentIds = [];
        titleField.text = "";
        bodyArea.text = "";
        isOpen = true;
        titleField.forceActiveFocus();
    }

    function openForNote(noteData) {
        noteId = noteData.noteId || noteData.id || "";
        createdAt = noteData.createdAt || "";
        selectedColor = noteData.noteColor || noteData.color || "#FFF59D";
        attachedImages = normalizeInitialImages(noteData.images);
        removedAttachmentIds = [];
        titleField.text = noteData.title || "";
        bodyArea.text = noteData.content || "";
        isOpen = true;
        titleField.forceActiveFocus();
    }

    function close() {
        isOpen = false;
    }

    function resolvedImageSource(path) {
        if (!path || path === "") {
            return "";
        }
        if (path.indexOf("://") !== -1) {
            return path;
        }
        return Qt.resolvedUrl("file://" + path);
    }

    Keys.onEscapePressed: function(event) {
        if (isOpen) {
            event.accepted = true;
            close();
            cancelled();
        }
    }

    FileDialog {
        id: imageFileDialog
        title: i18n("Attach Images")
        fileMode: FileDialog.OpenFiles
        nameFilters: [i18n("Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif)")]
        onAccepted: {
            const next = editorOverlay.attachedImages.slice();
            for (let i = 0; i < selectedFiles.length; i++) {
                const fileUrl = selectedFiles[i];
                next.push({
                    id: "",
                    localPath: fileUrl.toString(),
                    url: fileUrl,
                    isNew: true
                });
            }
            editorOverlay.attachedImages = next;
        }
    }

    // Dimmed backdrop over the grid (blocks clicks to cards underneath)
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.35)

        MouseArea {
            anchors.fill: parent
            onClicked: {
                // Consume backdrop clicks cleanly
            }
        }
    }

    // Floating editor card over the grid with smooth scale animation
    Kirigami.ShadowedRectangle {
        id: editorCard
        anchors {
            fill: parent
            margins: Kirigami.Units.smallSpacing
        }
        radius: Kirigami.Units.cornerRadius
        color: Kirigami.Theme.backgroundColor
        border.width: 1
        border.color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.2)

        shadow.size: Kirigami.Units.gridUnit
        shadow.color: Qt.rgba(0, 0, 0, 0.35)
        shadow.yOffset: 4

        scale: editorOverlay.isOpen ? 1.0 : 0.94
        Behavior on scale {
            NumberAnimation {
                duration: Kirigami.Units.shortDuration
                easing.type: Easing.OutCubic
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Top color accent bar
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 5
                color: editorOverlay.selectedColor
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: Kirigami.Units.smallSpacing * 1.5
                spacing: Kirigami.Units.smallSpacing

                // Top action bar: Back arrow, insert-image, Delete, Cancel, Save
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    PlasmaComponents3.ToolButton {
                        icon.name: "go-previous"
                        onClicked: {
                            editorOverlay.close();
                            editorOverlay.cancelled();
                        }
                        PlasmaComponents3.ToolTip.visible: hovered
                        PlasmaComponents3.ToolTip.text: i18n("Back")
                    }

                    Item { Layout.fillWidth: true }

                    PlasmaComponents3.ToolButton {
                        icon.name: "insert-image"
                        onClicked: imageFileDialog.open()
                        PlasmaComponents3.ToolTip.visible: hovered
                        PlasmaComponents3.ToolTip.text: i18n("Attach image")
                    }

                    PlasmaComponents3.ToolButton {
                        visible: editorOverlay.noteId !== ""
                        icon.name: "edit-delete"
                        icon.color: Kirigami.Theme.negativeTextColor
                        onClicked: {
                            const idToDelete = editorOverlay.noteId;
                            editorOverlay.close();
                            editorOverlay.deleted(idToDelete);
                        }
                        PlasmaComponents3.ToolTip.visible: hovered
                        PlasmaComponents3.ToolTip.text: i18n("Delete note")
                    }

                    PlasmaComponents3.Button {
                        icon.name: "dialog-cancel"
                        text: i18n("Cancel")
                        onClicked: {
                            editorOverlay.close();
                            editorOverlay.cancelled();
                        }
                    }

                    PlasmaComponents3.Button {
                        icon.name: "document-save"
                        text: i18n("Save")
                        highlighted: true
                        enabled: titleField.text.trim().length > 0
                            || bodyArea.text.trim().length > 0
                            || editorOverlay.attachedImages.length > 0
                        onClicked: {
                            const newImageUrls = [];
                            for (let i = 0; i < editorOverlay.attachedImages.length; i++) {
                                const item = editorOverlay.attachedImages[i];
                                if (item && item.isNew && (item.url || item.localPath)) {
                                    newImageUrls.push(item.url || item.localPath);
                                }
                            }
                            const payload = {
                                id: editorOverlay.noteId,
                                title: titleField.text,
                                content: bodyArea.text,
                                color: editorOverlay.selectedColor,
                                createdAt: editorOverlay.createdAt,
                                newImageUrls: newImageUrls,
                                removedAttachmentIds: editorOverlay.removedAttachmentIds.slice()
                            };
                            editorOverlay.close();
                            editorOverlay.saved(payload);
                        }
                    }
                }

                // Color picker row (kept on separate row so narrow widgets never overflow)
                Row {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing * 0.6

                    Repeater {
                        model: editorOverlay.paletteColors
                        delegate: Rectangle {
                            width: Math.round(Kirigami.Units.gridUnit * 1.1)
                            height: width
                            radius: width / 2
                            color: modelData
                            border.width: editorOverlay.selectedColor === modelData ? 2 : 1
                            border.color: editorOverlay.selectedColor === modelData
                                ? Kirigami.Theme.highlightColor
                                : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.3)

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: editorOverlay.selectedColor = modelData
                            }
                        }
                    }
                }

                // Large-font Title field
                PlasmaComponents3.TextField {
                    id: titleField
                    Layout.fillWidth: true
                    placeholderText: i18n("Title...")
                    font.pointSize: Math.round(Kirigami.Theme.defaultFont.pointSize * 1.4)
                    font.bold: true
                }

                // Scrollable TextArea filling the remaining space
                PlasmaComponents3.ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true

                    PlasmaComponents3.TextArea {
                        id: bodyArea
                        placeholderText: i18n("Write your note here...")
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                    }
                }

                // Attached images preview strip with remove buttons
                ListView {
                    id: attachmentsStrip
                    visible: count > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? Kirigami.Units.gridUnit * 4.6 : 0
                    orientation: ListView.Horizontal
                    spacing: Kirigami.Units.smallSpacing
                    clip: true
                    model: editorOverlay.attachedImages

                    delegate: Rectangle {
                        width: Kirigami.Units.gridUnit * 4.5
                        height: Kirigami.Units.gridUnit * 4.5
                        radius: Kirigami.Units.smallSpacing
                        clip: true
                        color: Kirigami.Theme.alternateBackgroundColor
                        border.width: 1
                        border.color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.25)

                        Image {
                            anchors.fill: parent
                            source: editorOverlay.resolvedImageSource(modelData ? modelData.localPath : "")
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            cache: true
                        }

                        Rectangle {
                            anchors {
                                top: parent.top
                                right: parent.right
                                margins: 3
                            }
                            width: Kirigami.Units.iconSizes.small + 6
                            height: width
                            radius: width / 2
                            color: Qt.rgba(0, 0, 0, 0.65)

                            Kirigami.Icon {
                                anchors.centerIn: parent
                                source: "window-close"
                                implicitWidth: Kirigami.Units.iconSizes.small
                                implicitHeight: Kirigami.Units.iconSizes.small
                                color: "#ffffff"
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    const item = editorOverlay.attachedImages[index];
                                    if (item && !item.isNew && item.id) {
                                        const removed = editorOverlay.removedAttachmentIds.slice();
                                        removed.push(item.id);
                                        editorOverlay.removedAttachmentIds = removed;
                                    }
                                    const next = editorOverlay.attachedImages.slice();
                                    next.splice(index, 1);
                                    editorOverlay.attachedImages = next;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
