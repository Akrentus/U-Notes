import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents3
import org.kde.unotes.private as UNotesPrivate

PlasmaComponents3.Dialog {
    id: root
    title: i18n("Google Drive Account")
    modal: true
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width * 0.92 : Kirigami.Units.gridUnit * 24, Kirigami.Units.gridUnit * 26)
    standardButtons: PlasmaComponents3.Dialog.Close

    readonly property var auth: UNotesPrivate.BackendFacade.auth
    readonly property var sync: UNotesPrivate.BackendFacade.sync
    readonly property string combinedError: auth.errorMessage.length > 0
        ? auth.errorMessage
        : sync.lastError

    onOpened: {
        clientIdField.text = auth.clientId
        clientSecretField.text = auth.clientSecret
    }

    FileDialog {
        id: credentialsFileDialog
        title: i18n("Import Google OAuth client_secret.json")
        fileMode: FileDialog.OpenFile
        nameFilters: [i18n("JSON files (*.json)"), i18n("All files (*)")]
        onAccepted: {
            if (root.auth.importCredentialsFile(selectedFile)) {
                clientIdField.text = root.auth.clientId
                clientSecretField.text = root.auth.clientSecret
            }
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: Kirigami.Units.smallSpacing

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            type: Kirigami.MessageType.Error
            visible: root.combinedError.length > 0
            text: root.combinedError
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: !root.auth.isAuthenticated
            spacing: Kirigami.Units.smallSpacing

            PlasmaComponents3.Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: i18n("Enter your Google OAuth Desktop Client ID and Client Secret, or import client_secret.json:")
            }

            PlasmaComponents3.Button {
                text: i18n("Import client_secret.json…")
                icon.name: "document-open"
                enabled: !root.auth.isAuthenticating
                onClicked: credentialsFileDialog.open()
            }

            PlasmaComponents3.TextField {
                id: clientIdField
                Layout.fillWidth: true
                placeholderText: i18n("Client ID")
            }

            PlasmaComponents3.TextField {
                id: clientSecretField
                Layout.fillWidth: true
                echoMode: TextInput.Password
                placeholderText: i18n("Client Secret")
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                PlasmaComponents3.Button {
                    text: root.auth.isAuthenticating ? i18n("Waiting for browser…") : i18n("Sign in with Google")
                    icon.name: "im-google"
                    enabled: !root.auth.isAuthenticating && clientIdField.text.trim().length > 0
                    Layout.fillWidth: true
                    onClicked: {
                        root.auth.setClientCredentials(clientIdField.text, clientSecretField.text)
                        root.auth.startLogin()
                    }
                }

                PlasmaComponents3.Button {
                    visible: root.auth.isAuthenticating
                    text: i18n("Cancel")
                    icon.name: "dialog-cancel"
                    onClicked: root.auth.cancelLogin()
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: root.auth.isAuthenticated
            spacing: Kirigami.Units.smallSpacing

            PlasmaComponents3.Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: root.auth.userEmail.length > 0
                    ? i18n("Signed in as %1", root.auth.userEmail)
                    : i18n("Signed in to Google Drive")
            }

            PlasmaComponents3.Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                opacity: 0.75
                text: root.sync.statusText.length > 0
                    ? root.sync.statusText
                    : (root.sync.lastSyncIso.length > 0
                        ? i18n("Last sync: %1", root.sync.lastSyncIso)
                        : i18n("Ready to sync"))
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                PlasmaComponents3.Button {
                    text: root.sync.isSyncing ? i18n("Syncing…") : i18n("Sync Now")
                    icon.name: "view-refresh"
                    enabled: !root.sync.isSyncing
                    onClicked: UNotesPrivate.BackendFacade.syncNow()
                }

                PlasmaComponents3.Button {
                    text: i18n("Sign Out")
                    icon.name: "system-log-out"
                    onClicked: UNotesPrivate.BackendFacade.logoutAndReset()
                }
            }
        }
    }
}
