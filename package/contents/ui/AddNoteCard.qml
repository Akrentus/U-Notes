import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents3

Item {
    id: root
    signal clicked()

    Kirigami.ShadowedRectangle {
        anchors.fill: parent
        radius: Kirigami.Units.cornerRadius
        color: hoverArea.containsMouse
            ? Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.12)
            : Qt.rgba(Kirigami.Theme.backgroundColor.r, Kirigami.Theme.backgroundColor.g, Kirigami.Theme.backgroundColor.b, 0.55)
        border.width: 2
        border.color: hoverArea.containsMouse
            ? Kirigami.Theme.highlightColor
            : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.25)

        shadow.size: Kirigami.Units.smallSpacing
        shadow.color: Qt.rgba(0, 0, 0, 0.15)
        shadow.yOffset: 2

        ColumnLayout {
            anchors.centerIn: parent
            spacing: Kirigami.Units.smallSpacing

            Kirigami.Icon {
                Layout.alignment: Qt.AlignHCenter
                source: "list-add"
                implicitWidth: Kirigami.Units.iconSizes.large
                implicitHeight: Kirigami.Units.iconSizes.large
                color: hoverArea.containsMouse ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
            }

            PlasmaComponents3.Label {
                Layout.alignment: Qt.AlignHCenter
                text: "ADD NOTE"
                font.weight: Font.DemiBold
                font.letterSpacing: 0.8
                color: hoverArea.containsMouse ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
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
