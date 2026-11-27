#include "SyncEngine.h"
#include "AuthManager.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSet>

namespace UNotes {

namespace {
constexpr auto kConfigFile = "unotesrc";
constexpr auto kDriveFolderName = "U-notes";

QDateTime parseIsoUtc(const QString &iso)
{
    QDateTime dt = QDateTime::fromString(iso, Qt::ISODateWithMs);
    if (!dt.isValid()) {
        dt = QDateTime::fromString(iso, Qt::ISODate);
    }
    return dt.toUTC();
}
} // namespace

SyncEngine::SyncEngine(LocalDatabase *db,
                       IDriveClient *drive,
                       AuthManager *auth,
                       bool persistSettings,
                       QObject *parent)
    : QObject(parent)
    , m_db(db)
    , m_drive(drive)
    , m_auth(auth)
    , m_persistSettings(persistSettings)
{
    if (m_persistSettings) {
        loadSettings();
    }
    configureTimers();
}

bool SyncEngine::isSyncing() const
{
    return m_isSyncing;
}

QString SyncEngine::lastSyncIso() const
{
    return m_lastSyncIso;
}

QString SyncEngine::lastError() const
{
    return m_lastError;
}

QString SyncEngine::statusText() const
{
    return m_statusText;
}

int SyncEngine::syncIntervalMinutes() const
{
    return m_syncIntervalMinutes;
}

bool SyncEngine::autoSyncEnabled() const
{
    return m_autoSyncEnabled;
}

void SyncEngine::setSyncIntervalMinutes(int minutes)
{
    const int clamped = qBound(1, minutes, 120);
    if (m_syncIntervalMinutes == clamped) {
        return;
    }
    m_syncIntervalMinutes = clamped;
    saveSettings();
    configureTimers();
    Q_EMIT settingsChanged();
}

void SyncEngine::setAutoSyncEnabled(bool enabled)
{
    if (m_autoSyncEnabled == enabled) {
        return;
    }
    m_autoSyncEnabled = enabled;
    saveSettings();
    configureTimers();
    Q_EMIT settingsChanged();
}

void SyncEngine::loadSettings()
{
    const KSharedConfig::Ptr cfg = KSharedConfig::openConfig(QString::fromLatin1(kConfigFile));
    const KConfigGroup general(cfg, QStringLiteral("General"));
    m_syncIntervalMinutes = qBound(1, general.readEntry(QStringLiteral("syncIntervalMinutes"), 5), 120);
    m_autoSyncEnabled = general.readEntry(QStringLiteral("autoSyncEnabled"), true);

    const KConfigGroup drive(cfg, QStringLiteral("GoogleDrive"));
    m_folderId = drive.readEntry(QStringLiteral("driveFolderId"), QString());
    m_lastSyncIso = drive.readEntry(QStringLiteral("lastSyncIso"), QString());
}

void SyncEngine::saveSettings()
{
    if (!m_persistSettings) {
        return;
    }
    const KSharedConfig::Ptr cfg = KSharedConfig::openConfig(QString::fromLatin1(kConfigFile));
    KConfigGroup general(cfg, QStringLiteral("General"));
    general.writeEntry(QStringLiteral("syncIntervalMinutes"), m_syncIntervalMinutes);
    general.writeEntry(QStringLiteral("autoSyncEnabled"), m_autoSyncEnabled);

    KConfigGroup drive(cfg, QStringLiteral("GoogleDrive"));
    drive.writeEntry(QStringLiteral("driveFolderId"), m_folderId);
    drive.writeEntry(QStringLiteral("lastSyncIso"), m_lastSyncIso);
    cfg->sync();
}

void SyncEngine::configureTimers()
{
    m_debounceTimer.setSingleShot(true);
    m_debounceTimer.setInterval(1500);
    disconnect(&m_debounceTimer, nullptr, this, nullptr);
    connect(&m_debounceTimer, &QTimer::timeout, this, &SyncEngine::syncNow);

    m_autoSyncTimer.setInterval(m_syncIntervalMinutes * 60 * 1000);
    disconnect(&m_autoSyncTimer, nullptr, this, nullptr);
    connect(&m_autoSyncTimer, &QTimer::timeout, this, &SyncEngine::syncNow);

    if (m_autoSyncEnabled) {
        m_autoSyncTimer.start();
    } else {
        m_autoSyncTimer.stop();
    }
}

void SyncEngine::scheduleDebouncedSync()
{
    if (m_auth && !m_auth->isAuthenticated()) {
        return;
    }
    m_debounceTimer.start();
}

void SyncEngine::resetFolderCache()
{
    m_folderId.clear();
    m_lastSyncIso.clear();
    m_lastError.clear();
    m_statusText.clear();
    saveSettings();
    Q_EMIT syncStateChanged();
}

void SyncEngine::setSyncError(const QString &err)
{
    m_lastError = err;
    m_statusText = err;
}

void SyncEngine::syncNow()
{
    if (m_auth && !m_auth->isAuthenticated()) {
        return;
    }
    if (!m_drive || !m_db) {
        return;
    }
    if (m_isSyncing) {
        m_syncQueuedWhileBusy = true;
        return;
    }

    m_isSyncing = true;
    m_syncQueuedWhileBusy = false;
    m_lastError.clear();
    m_statusText = i18n("Syncing with Google Drive...");
    Q_EMIT syncStateChanged();

    fetchUserInfoIfNeeded();
    ensureFolderStep();
}

void SyncEngine::fetchUserInfoIfNeeded()
{
    if (!m_auth || !m_auth->userEmail().isEmpty()) {
        return;
    }
    m_drive->fetchUserInfo([this](const DriveUserInfo &user, const QString &error) {
        if (error.isEmpty() && !user.emailAddress.isEmpty() && m_auth) {
            m_auth->setUserInfo(user.displayName, user.emailAddress);
        }
    });
}

void SyncEngine::ensureFolderStep()
{
    if (!m_folderId.isEmpty()) {
        flushQueueStep();
        return;
    }

    m_drive->findFolder(QString::fromLatin1(kDriveFolderName), [this](const QString &foundId, const QString &error) {
        if (!error.isEmpty()) {
            finishSync(false, error);
            return;
        }
        if (!foundId.isEmpty()) {
            m_folderId = foundId;
            saveSettings();
            flushQueueStep();
            return;
        }

        m_drive->createFolder(QString::fromLatin1(kDriveFolderName),
                              [this](const QString &createdId, const QString &createErr) {
                                  if (!createErr.isEmpty() || createdId.isEmpty()) {
                                      finishSync(false, createErr.isEmpty() ? i18n("Failed to create U-notes folder.") : createErr);
                                      return;
                                  }
                                  m_folderId = createdId;
                                  saveSettings();
                                  flushQueueStep();
                              });
    });
}

void SyncEngine::flushQueueStep()
{
    const QList<SyncQueueEntry> pending = m_db->pendingOperations();
    if (pending.isEmpty()) {
        listRemoteFilesStep(QString(), {});
        return;
    }

    const SyncQueueEntry item = pending.first();

    if (item.operation == QStringLiteral("UPLOAD_IMAGE")) {
        const auto att = m_db->attachmentById(item.attachmentId);
        if (!att || att->trashed || att->localPath.isEmpty()) {
            m_db->removeQueueEntry(item.seqId);
            flushQueueStep();
            return;
        }
        if (!att->driveFileId.isEmpty()) {
            m_db->removeQueueEntry(item.seqId);
            flushQueueStep();
            return;
        }
        QFile f(att->localPath);
        if (!f.open(QIODevice::ReadOnly)) {
            m_db->removeQueueEntry(item.seqId);
            flushQueueStep();
            return;
        }
        const QByteArray bytes = f.readAll();
        m_drive->uploadMultipartFile(
            QString(),
            att->fileName,
            m_folderId,
            att->mimeType,
            bytes,
            [this, item](const DriveFileMetadata &meta, const QString &err) {
                if (!err.isEmpty() || meta.id.isEmpty()) {
                    m_db->incrementRetryCount(item.seqId);
                    finishSync(false, err);
                    return;
                }
                m_db->setAttachmentDriveFileId(item.attachmentId, meta.id);
                m_db->removeQueueEntry(item.seqId);
                flushQueueStep();
            });
        return;
    }

    if (item.operation == QStringLiteral("UPSERT_NOTE")) {
        const auto note = m_db->noteById(item.noteId);
        if (!note || note->trashed) {
            m_db->removeQueueEntry(item.seqId);
            flushQueueStep();
            return;
        }

        const QByteArray jsonBytes = serializeNoteToDriveJson(*note);
        const QString fileName = QStringLiteral("note_%1.json").arg(note->id);
        m_drive->uploadMultipartFile(
            note->driveFileId,
            fileName,
            m_folderId,
            QStringLiteral("application/json"),
            jsonBytes,
            [this, item, noteId = note->id](const DriveFileMetadata &meta, const QString &err) {
                if (!err.isEmpty() || meta.id.isEmpty()) {
                    m_db->incrementRetryCount(item.seqId);
                    m_db->setNoteSyncError(noteId);
                    finishSync(false, err);
                    return;
                }
                m_db->setNoteSyncCompleted(noteId, meta.id, meta.modifiedTime);
                m_db->removeQueueEntry(item.seqId);
                Q_EMIT notesUpdated();
                flushQueueStep();
            });
        return;
    }

    if (item.operation == QStringLiteral("TRASH_IMAGE") || item.operation == QStringLiteral("TRASH_NOTE")) {
        if (item.driveFileId.isEmpty()) {
            m_db->removeQueueEntry(item.seqId);
            flushQueueStep();
            return;
        }
        m_drive->trashFile(item.driveFileId, [this, item](const QString &err) {
            if (!err.isEmpty()) {
                m_db->incrementRetryCount(item.seqId);
                finishSync(false, err);
                return;
            }
            m_db->removeQueueEntry(item.seqId);
            if (item.operation == QStringLiteral("TRASH_NOTE")) {
                m_db->deleteNotePermanently(item.noteId);
            }
            flushQueueStep();
        });
        return;
    }

    m_db->removeQueueEntry(item.seqId);
    flushQueueStep();
}

void SyncEngine::listRemoteFilesStep(const QString &pageToken, QList<DriveFileMetadata> accumulated)
{
    m_drive->listFiles(
        m_folderId,
        pageToken,
        [this, accumulated](const QList<DriveFileMetadata> &files, const QString &nextToken, const QString &err) mutable {
            if (!err.isEmpty()) {
                // If cached folderId became invalid/not found, clear it so next sync recreates or re-finds it
                if (err.contains(QStringLiteral("not found"), Qt::CaseInsensitive) && !m_folderId.isEmpty()) {
                    m_folderId.clear();
                    saveSettings();
                }
                finishSync(false, err);
                return;
            }

            accumulated.append(files);
            if (!nextToken.isEmpty()) {
                listRemoteFilesStep(nextToken, std::move(accumulated));
                return;
            }

            reconcileRemoteStep(accumulated);
        });
}

ConflictResolution SyncEngine::resolveConflict(const std::optional<NoteItem> &localNote,
                                               const NoteItem &remoteNote,
                                               const DriveFileMetadata &remoteMeta)
{
    if (!localNote) {
        return remoteMeta.trashed ? ConflictResolution::DeleteLocal : ConflictResolution::ApplyRemote;
    }

    if (localNote->trashed && !localNote->dirty) {
        return ConflictResolution::DeleteLocal;
    }

    const QDateTime localUpdated = parseIsoUtc(localNote->updatedAt);
    const QDateTime remoteUpdated = parseIsoUtc(!remoteNote.updatedAt.isEmpty() ? remoteNote.updatedAt : remoteMeta.modifiedTime);

    if (remoteMeta.trashed) {
        if (localNote->dirty && localUpdated.isValid() && remoteUpdated.isValid() && localUpdated > remoteUpdated) {
            return ConflictResolution::KeepLocal;
        }
        return ConflictResolution::DeleteLocal;
    }

    if (localNote->dirty) {
        if (localUpdated.isValid() && remoteUpdated.isValid() && localUpdated >= remoteUpdated) {
            return ConflictResolution::KeepLocal;
        }
        return ConflictResolution::ApplyRemote;
    }

    if (!remoteUpdated.isValid() || localNote->remoteModifiedTime != remoteMeta.modifiedTime) {
        return ConflictResolution::ApplyRemote;
    }

    return ConflictResolution::KeepLocal;
}

void SyncEngine::reconcileRemoteStep(const QList<DriveFileMetadata> &remoteFiles)
{
    QList<DriveFileMetadata> notesToDownload;
    QSet<QString> seenRemoteNoteFileIds;

    for (const auto &meta : remoteFiles) {
        const bool isJsonNote =
            meta.mimeType == QStringLiteral("application/json") || meta.name.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive);
        if (!isJsonNote) {
            continue;
        }

        seenRemoteNoteFileIds.insert(meta.id);
        const auto localNote = m_db->noteByDriveFileId(meta.id);

        if (meta.trashed) {
            if (localNote && !localNote->dirty) {
                m_db->deleteNotePermanently(localNote->id);
            }
            continue;
        }

        if (!localNote || localNote->remoteModifiedTime != meta.modifiedTime) {
            notesToDownload.append(meta);
        }
    }

    // Remove local synced notes that disappeared completely from the Drive folder
    const auto localActive = m_db->loadActiveNotes();
    for (const auto &local : localActive) {
        if (!local.driveFileId.isEmpty() && !local.dirty && !seenRemoteNoteFileIds.contains(local.driveFileId)) {
            m_db->deleteNotePermanently(local.id);
        }
    }

    if (notesToDownload.isEmpty()) {
        // Still check if any active note lacks local cached images
        QList<NoteAttachment> missingImages;
        for (const auto &note : m_db->loadActiveNotes()) {
            for (const auto &att : note.attachments) {
                if (!att.trashed && !att.driveFileId.isEmpty() && (att.localPath.isEmpty() || !QFile::exists(att.localPath))) {
                    missingImages.append(att);
                }
            }
        }
        downloadMissingImagesStep(missingImages);
        return;
    }

    auto remaining = std::make_shared<int>(notesToDownload.size());
    for (const auto &meta : notesToDownload) {
        m_drive->downloadFile(meta.id, [this, meta, remaining](const QByteArray &data, const QString &err) {
            if (err.isEmpty() && !data.isEmpty()) {
                NoteItem remoteNote;
                if (parseNoteFromDriveJson(data, meta, remoteNote)) {
                    const auto localById = m_db->noteById(remoteNote.id);
                    const ConflictResolution action = resolveConflict(localById, remoteNote, meta);
                    if (action == ConflictResolution::ApplyRemote) {
                        m_db->upsertRemoteNote(remoteNote);
                    } else if (action == ConflictResolution::DeleteLocal) {
                        m_db->deleteNotePermanently(remoteNote.id);
                    } else if (action == ConflictResolution::KeepLocal && localById) {
                        m_db->enqueueOperation(QStringLiteral("UPSERT_NOTE"), localById->id, QString(), localById->driveFileId);
                    }
                }
            }

            (*remaining)--;
            if (*remaining == 0) {
                QList<NoteAttachment> missingImages;
                for (const auto &note : m_db->loadActiveNotes()) {
                    for (const auto &att : note.attachments) {
                        if (!att.trashed && !att.driveFileId.isEmpty() &&
                            (att.localPath.isEmpty() || !QFile::exists(att.localPath))) {
                            missingImages.append(att);
                        }
                    }
                }
                downloadMissingImagesStep(missingImages);
            }
        });
    }
}

void SyncEngine::downloadMissingImagesStep(QList<NoteAttachment> pendingDownloads)
{
    if (pendingDownloads.isEmpty()) {
        finishSync(true);
        return;
    }

    QDir().mkpath(m_db->imagesDir());
    auto remaining = std::make_shared<int>(pendingDownloads.size());

    for (const auto &att : pendingDownloads) {
        m_drive->downloadFile(att.driveFileId, [this, att, remaining](const QByteArray &data, const QString &err) {
            if (err.isEmpty() && !data.isEmpty()) {
                const QString safeName = QFileInfo(att.fileName).fileName();
                const QString localPath = m_db->imagesDir() + QStringLiteral("/") + safeName;
                QFile out(localPath);
                if (out.open(QIODevice::WriteOnly)) {
                    out.write(data);
                    out.close();
                    m_db->updateAttachmentLocalPath(att.id, localPath);
                }
            }

            (*remaining)--;
            if (*remaining == 0) {
                finishSync(true);
            }
        });
    }
}

void SyncEngine::finishSync(bool success, const QString &error)
{
    m_isSyncing = false;
    if (success) {
        m_lastSyncIso = currentUtcIso();
        m_lastError.clear();
        m_statusText = i18n("Synced");
        saveSettings();
    } else {
        setSyncError(error);
    }

    Q_EMIT notesUpdated();
    Q_EMIT syncStateChanged();

    if (m_syncQueuedWhileBusy) {
        m_syncQueuedWhileBusy = false;
        QTimer::singleShot(100, this, &SyncEngine::syncNow);
    }
}

} // namespace UNotes
