import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents3

Item {
    id: root

    property string noteId: ""
    property string noteTitle: ""
    property string noteContent: ""
    property string noteColor: "#FFF59D"
    property string updatedAt: ""
    property string previewImagePath: ""
    property string syncStatus: "synced"

    signal clicked()

    function resolvedImageSource(path) {
        if (!path || path === "") {
            return "";
        }
        if (path.indexOf("://") !== -1) {
            return path;
        }
        return Qt.resolvedUrl("file://" + path);
    }

    Kirigami.ShadowedRectangle {
        id: cardFrame
        anchors.fill: parent
        radius: Kirigami.Units.cornerRadius
        clip: true

        color: Qt.tint(
            Kirigami.Theme.backgroundColor,
            Qt.rgba(Qt.color(root.noteColor).r, Qt.color(root.noteColor).g, Qt.color(root.noteColor).b, hoverArea.containsMouse ? 0.28 : 0.18)
        )
        border.width: 1
        border.color: hoverArea.containsMouse
            ? Kirigami.Theme.highlightColor
            : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.18)

        shadow.size: hoverArea.containsMouse ? Kirigami.Units.gridUnit * 0.7 : Kirigami.Units.smallSpacing
        shadow.color: Qt.rgba(0, 0, 0, 0.22)
        shadow.yOffset: 2

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Top color strip matching note color
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 5
                color: root.noteColor
            }

            // Optional thumbnail of first attached image
            Item {
                visible: root.previewImagePath !== ""
                Layout.fillWidth: true
                Layout.preferredHeight: Math.round(root.height * 0.44)
                clip: true

                Image {
                    anchors.fill: parent
                    source: root.resolvedImageSource(root.previewImagePath)
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: true
                }
            }

            // Note title, preview text, and footer metadata
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: Kirigami.Units.smallSpacing * 1.5
                spacing: Kirigami.Units.smallSpacing * 0.5

                Kirigami.Heading {
                    visible: root.noteTitle !== ""
                    Layout.fillWidth: true
                    text: root.noteTitle
                    level: 4
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                PlasmaComponents3.Label {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    text: root.noteContent !== "" ? root.noteContent : (root.noteTitle === "" ? i18n("Empty note") : "")
                    opacity: root.noteContent !== "" ? 0.9 : 0.5
                    wrapMode: Text.WordWrap
                    elide: Text.ElideRight
                    maximumLineCount: root.previewImagePath !== "" ? 2 : 5
                    verticalAlignment: Text.AlignTop
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize * 0.92
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    PlasmaComponents3.Label {
                        Layout.fillWidth: true
                        text: root.updatedAt !== ""
                            ? Qt.formatDateTime(new Date(root.updatedAt), "dd MMM HH:mm")
                            : ""
                        opacity: 0.65
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                        elide: Text.ElideRight
                    }

                    Kirigami.Icon {
                        visible: root.syncStatus !== "synced"
                        source: root.syncStatus === "error" ? "emblem-warning" : "cloud-upload"
                        implicitWidth: Kirigami.Units.iconSizes.small
                        implicitHeight: Kirigami.Units.iconSizes.small
                        color: root.syncStatus === "error" ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.neutralTextColor
                    }
                }
            }
        }

        MouseArea {
            id: hoverArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.clicked()
        }
    }
}
