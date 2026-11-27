import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents3

ColumnLayout {
    id: gridPage
    spacing: Kirigami.Units.smallSpacing

    required property var notesModel
    property bool isAuthenticated: false
    property string userEmail: ""
    property bool isSyncing: false
    property string syncStatusText: ""
    property string errorText: ""

    signal addNoteRequested()
    signal editNoteRequested(var noteData)
    signal accountClicked()
    signal syncRequested()

    // Header bar: "U-NOTES" on left, Sync and Account buttons on right
    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: Kirigami.Units.smallSpacing
        Layout.rightMargin: Kirigami.Units.smallSpacing
        Layout.topMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Heading {
            text: "U-NOTES"
            level: 1
            font.weight: Font.Bold
            font.letterSpacing: 1.2
            Layout.fillWidth: true
            elide: Text.ElideRight
        }

        PlasmaComponents3.ToolButton {
            visible: gridPage.isAuthenticated
            enabled: !gridPage.isSyncing
            icon.name: gridPage.isSyncing ? "" : "view-refresh"
            onClicked: gridPage.syncRequested()

            PlasmaComponents3.BusyIndicator {
                anchors.centerIn: parent
                running: gridPage.isSyncing
                visible: gridPage.isSyncing
                implicitWidth: Kirigami.Units.iconSizes.smallMedium
                implicitHeight: Kirigami.Units.iconSizes.smallMedium
            }

            PlasmaComponents3.ToolTip.visible: hovered
            PlasmaComponents3.ToolTip.text: gridPage.syncStatusText !== ""
                ? gridPage.syncStatusText
                : i18n("Sync with Google Drive")
        }

        PlasmaComponents3.ToolButton {
            id: accountButton
            icon.name: "user-identity"
            icon.color: gridPage.isAuthenticated
                ? Kirigami.Theme.textColor
                : Kirigami.Theme.negativeTextColor
            onClicked: gridPage.accountClicked()

            background: Rectangle {
                radius: Kirigami.Units.smallSpacing
                color: {
                    if (!gridPage.isAuthenticated) {
                        return Qt.rgba(Kirigami.Theme.negativeTextColor.r,
                                       Kirigami.Theme.negativeTextColor.g,
                                       Kirigami.Theme.negativeTextColor.b,
                                       accountButton.hovered ? 0.25 : 0.14);
                    }
                    return accountButton.hovered
                        ? Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.1)
                        : "transparent";
                }
                border.width: gridPage.isAuthenticated ? 0 : 1
                border.color: Kirigami.Theme.negativeTextColor
            }

            Rectangle {
                visible: !gridPage.isAuthenticated
                width: Math.round(Kirigami.Units.gridUnit * 0.45)
                height: width
                radius: width / 2
                color: Kirigami.Theme.negativeTextColor
                anchors {
                    right: parent.right
                    top: parent.top
                    margins: 2
                }
            }

            PlasmaComponents3.ToolTip.visible: hovered
            PlasmaComponents3.ToolTip.text: gridPage.isAuthenticated
                ? i18n("Signed in as %1", gridPage.userEmail)
                : i18n("Not signed in — local cache mode")
        }
    }

    Kirigami.InlineMessage {
        Layout.fillWidth: true
        Layout.leftMargin: Kirigami.Units.smallSpacing
        Layout.rightMargin: Kirigami.Units.smallSpacing
        type: Kirigami.MessageType.Error
        visible: gridPage.errorText !== ""
        text: gridPage.errorText
    }

    // Scrollable main grid area with always-visible vertical scrollbar on the right
    PlasmaComponents3.ScrollView {
        id: scrollView
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        PlasmaComponents3.ScrollBar.horizontal.policy: PlasmaComponents3.ScrollBar.AlwaysOff
        PlasmaComponents3.ScrollBar.vertical.policy: PlasmaComponents3.ScrollBar.AlwaysOn

        GridView {
            id: notesGrid
            model: gridPage.notesModel
            clip: true

            readonly property real usableWidth: Math.max(Kirigami.Units.gridUnit * 9, width)
            readonly property int columns: Math.max(1, Math.floor(usableWidth / (Kirigami.Units.gridUnit * 9.5)))

            cellWidth: usableWidth / columns
            cellHeight: Kirigami.Units.gridUnit * 10

            delegate: Item {
                id: cellDelegate
                width: notesGrid.cellWidth
                height: notesGrid.cellHeight

                AddNoteCard {
                    visible: Boolean(model.isAddCard)
                    anchors.fill: parent
                    anchors.margins: Kirigami.Units.smallSpacing
                    onClicked: gridPage.addNoteRequested()
                }

                NoteCard {
                    visible: !Boolean(model.isAddCard)
                    anchors.fill: parent
                    anchors.margins: Kirigami.Units.smallSpacing
                    noteId: model.noteId || ""
                    noteTitle: model.title || ""
                    noteContent: model.content || ""
                    noteColor: model.noteColor || "#FFF59D"
                    updatedAt: model.updatedAt || ""
                    previewImagePath: model.previewImagePath || ""
                    syncStatus: model.syncStatus || "synced"
                    onClicked: gridPage.editNoteRequested({
                        id: model.noteId || "",
                        title: model.title || "",
                        content: model.content || "",
                        color: model.noteColor || "#FFF59D",
                        createdAt: model.createdAt || "",
                        images: model.images || []
                    })
                }
            }
        }
    }
}
