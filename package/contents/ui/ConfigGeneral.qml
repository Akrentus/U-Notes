import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM
import org.kde.plasma.components as PlasmaComponents3
import org.kde.plasma.plasmoid
import org.kde.unotes.private as UNotesPrivate

KCM.SimpleKCM {
    id: configPage

    property alias cfg_autoSyncEnabled: autoSyncCheck.checked
    property alias cfg_syncIntervalMinutes: intervalSpin.value
    property alias cfg_hideIconUnlessEditing: hideIconCheck.checked

    function saveConfig() {
        UNotesPrivate.BackendFacade.sync.autoSyncEnabled = autoSyncCheck.checked
        UNotesPrivate.BackendFacade.sync.syncIntervalMinutes = intervalSpin.value
    }

    Kirigami.FormLayout {
        PlasmaComponents3.CheckBox {
            id: autoSyncCheck
            Kirigami.FormData.label: i18n("Synchronization:")
            text: i18n("Enable periodic background sync")
        }

        PlasmaComponents3.CheckBox {
            id: hideIconCheck
            Kirigami.FormData.label: i18n("Panel icon:")
            text: i18n("Hide icon unless panel is in edit mode")
        }

        PlasmaComponents3.SpinBox {
            id: intervalSpin
            Kirigami.FormData.label: i18n("Sync interval (minutes):")
            enabled: autoSyncCheck.checked
            from: 1
            to: 120
        }

        PlasmaComponents3.Label {
            Kirigami.FormData.label: i18n("Google Account:")
            text: UNotesPrivate.BackendFacade.auth.isAuthenticated
                ? (UNotesPrivate.BackendFacade.auth.userEmail || i18n("Connected"))
                : i18n("Not signed in")
        }

        PlasmaComponents3.Label {
            Kirigami.FormData.label: i18n("Local cache:")
            text: UNotesPrivate.BackendFacade.storagePath
            opacity: 0.75
            elide: Text.ElideMiddle
            Layout.fillWidth: true
        }
    }
}
