#pragma once

#include "DriveClient.h"
#include "LocalDatabase.h"

#include <QObject>
#include <QString>
#include <QTimer>

#include <optional>

namespace UNotes {

class AuthManager;

enum class ConflictResolution {
    KeepLocal,
    ApplyRemote,
    DeleteLocal,
};

/**
 * @brief Coordinates bidirectional sync between LocalDatabase and Google Drive "U-notes" folder.
 */
class SyncEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isSyncing READ isSyncing NOTIFY syncStateChanged)
    Q_PROPERTY(QString lastSyncIso READ lastSyncIso NOTIFY syncStateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY syncStateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY syncStateChanged)
    Q_PROPERTY(int syncIntervalMinutes READ syncIntervalMinutes WRITE setSyncIntervalMinutes NOTIFY settingsChanged)
    Q_PROPERTY(bool autoSyncEnabled READ autoSyncEnabled WRITE setAutoSyncEnabled NOTIFY settingsChanged)

public:
    explicit SyncEngine(LocalDatabase *db,
                        IDriveClient *drive,
                        AuthManager *auth = nullptr,
                        bool persistSettings = true,
                        QObject *parent = nullptr);

    bool isSyncing() const;
    QString lastSyncIso() const;
    QString lastError() const;
    QString statusText() const;
    int syncIntervalMinutes() const;
    bool autoSyncEnabled() const;

    void setSyncIntervalMinutes(int minutes);
    void setAutoSyncEnabled(bool enabled);

    Q_INVOKABLE void syncNow();
    void scheduleDebouncedSync();
    void resetFolderCache();

    static ConflictResolution resolveConflict(const std::optional<NoteItem> &localNote,
                                            const NoteItem &remoteNote,
                                            const DriveFileMetadata &remoteMeta);

Q_SIGNALS:
    void syncStateChanged();
    void settingsChanged();
    void notesUpdated();

private:
    void loadSettings();
    void saveSettings();
    void configureTimers();
    void setSyncError(const QString &err);
    void finishSync(bool success, const QString &error = QString());

    void ensureFolderStep();
    void fetchUserInfoIfNeeded();
    void flushQueueStep();
    void listRemoteFilesStep(const QString &pageToken, QList<DriveFileMetadata> accumulated);
    void reconcileRemoteStep(const QList<DriveFileMetadata> &remoteFiles);
    void downloadMissingImagesStep(QList<NoteAttachment> pendingDownloads);

    LocalDatabase *m_db = nullptr;
    IDriveClient *m_drive = nullptr;
    AuthManager *m_auth = nullptr;
    bool m_persistSettings = true;

    bool m_isSyncing = false;
    bool m_syncQueuedWhileBusy = false;
    QString m_folderId;
    QString m_lastSyncIso;
    QString m_lastError;
    QString m_statusText;
    int m_syncIntervalMinutes = 5;
    bool m_autoSyncEnabled = true;

    QTimer m_autoSyncTimer;
    QTimer m_debounceTimer;
};

} // namespace UNotes
