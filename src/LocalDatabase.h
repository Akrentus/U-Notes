#pragma once

#include "NoteTypes.h"

#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include <QUrl>

#include <optional>

namespace UNotes {

/**
 * @brief Manages local SQLite persistence, offline sync queue, and cached image files.
 */
class LocalDatabase : public QObject
{
    Q_OBJECT
public:
    explicit LocalDatabase(const QString &storageDir = QString(), QObject *parent = nullptr);
    ~LocalDatabase() override;

    bool initialize();
    QString storageDir() const;
    QString imagesDir() const;

    QList<NoteItem> loadActiveNotes() const;
    std::optional<NoteItem> noteById(const QString &noteId) const;
    std::optional<NoteItem> noteByDriveFileId(const QString &driveFileId) const;
    std::optional<NoteAttachment> attachmentById(const QString &attachmentId) const;

    bool saveLocalNote(NoteItem &note, bool queueSync = true);
    bool upsertRemoteNote(const NoteItem &remoteNote);
    bool markNoteTrashed(const QString &noteId, bool queueSync = true);
    bool deleteNotePermanently(const QString &noteId);

    std::optional<NoteAttachment> addImageFromUrl(const QString &noteId, const QUrl &sourceUrl);
    bool removeAttachment(const QString &noteId, const QString &attachmentId, bool queueSync = true);
    bool updateAttachmentLocalPath(const QString &attachmentId, const QString &localPath);
    bool setAttachmentDriveFileId(const QString &attachmentId, const QString &driveFileId);
    bool setNoteSyncCompleted(const QString &noteId, const QString &driveFileId, const QString &remoteModifiedTime);
    bool setNoteSyncError(const QString &noteId);

    bool enqueueOperation(const QString &operation,
                          const QString &noteId,
                          const QString &attachmentId = QString(),
                          const QString &driveFileId = QString());
    QList<SyncQueueEntry> pendingOperations() const;
    bool removeQueueEntry(qint64 seqId);
    bool incrementRetryCount(qint64 seqId);

    bool resetDriveLinksForLogout();

private:
    bool createTables();
    QList<NoteAttachment> loadAttachmentsForNote(const QString &noteId, bool includeTrashed) const;
    bool saveAttachmentRecord(const NoteAttachment &att);
    QSqlDatabase database() const;

    QString m_storageDir;
    QString m_imagesDir;
    QString m_connectionName;
};

} // namespace UNotes
