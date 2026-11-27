#pragma once

#include "AuthManager.h"
#include "DriveClient.h"
#include "LocalDatabase.h"
#include "NotesModel.h"
#include "SyncEngine.h"

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>
#include <QVariantMap>

namespace UNotes {

/**
 * @brief QML singleton exposing U-Notes auth, sync, and note CRUD operations.
 */
class BackendFacade : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(UNotes::AuthManager *auth READ auth CONSTANT)
    Q_PROPERTY(UNotes::SyncEngine *sync READ sync CONSTANT)
    Q_PROPERTY(UNotes::NotesModel *notesModel READ notesModel CONSTANT)
    Q_PROPERTY(QString storagePath READ storagePath CONSTANT)

public:
    explicit BackendFacade(QObject *parent = nullptr);

    AuthManager *auth() const;
    SyncEngine *sync() const;
    NotesModel *notesModel() const;
    QString storagePath() const;

    Q_INVOKABLE QVariantMap getNote(const QString &noteId) const;
    Q_INVOKABLE QString createNote(const QString &title,
                                   const QString &content,
                                   const QString &color,
                                   const QVariantList &imageFileUrls);
    Q_INVOKABLE bool updateNote(const QString &noteId,
                                const QString &title,
                                const QString &content,
                                const QString &color);
    Q_INVOKABLE bool deleteNote(const QString &noteId);
    Q_INVOKABLE QVariantMap stageImageFromUrl(const QUrl &fileUrl);
    Q_INVOKABLE QVariantMap attachImageToNote(const QString &noteId, const QUrl &fileUrl);
    Q_INVOKABLE bool removeImageFromNote(const QString &noteId, const QString &attachmentId);
    Q_INVOKABLE void syncNow();
    Q_INVOKABLE void logoutAndReset();

private:
    LocalDatabase *m_db = nullptr;
    AuthManager *m_auth = nullptr;
    DriveClient *m_drive = nullptr;
    SyncEngine *m_sync = nullptr;
    NotesModel *m_model = nullptr;
};

} // namespace UNotes
