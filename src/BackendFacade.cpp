#include "BackendFacade.h"

#include <QUuid>

namespace UNotes {

BackendFacade::BackendFacade(QObject *parent)
    : QObject(parent)
    , m_db(new LocalDatabase(QString(), this))
    , m_auth(new AuthManager(this, true))
    , m_drive(new DriveClient(m_auth, this))
    , m_sync(new SyncEngine(m_db, m_drive, m_auth, true, this))
{
    m_db->initialize();
    m_model = new NotesModel(m_db, this);

    connect(m_sync, &SyncEngine::notesUpdated, m_model, &NotesModel::reload);
    connect(m_auth, &AuthManager::loginSucceeded, m_sync, &SyncEngine::syncNow);

    // Sync once on startup when KWallet unlocks tokens asynchronously
    auto initialSyncDone = std::make_shared<bool>(false);
    connect(m_auth, &AuthManager::authStateChanged, this, [this, initialSyncDone]() {
        if (!*initialSyncDone && m_auth->isAuthenticated()) {
            *initialSyncDone = true;
            m_sync->syncNow();
        }
    });

    if (m_auth->isAuthenticated()) {
        *initialSyncDone = true;
        m_sync->syncNow();
    }
}

AuthManager *BackendFacade::auth() const
{
    return m_auth;
}

SyncEngine *BackendFacade::sync() const
{
    return m_sync;
}

NotesModel *BackendFacade::notesModel() const
{
    return m_model;
}

QString BackendFacade::storagePath() const
{
    return m_db->storageDir();
}

QVariantMap BackendFacade::getNote(const QString &noteId) const
{
    const auto note = m_db->noteById(noteId);
    if (!note || note->trashed) {
        return {};
    }
    return note->toVariantMap();
}

QString BackendFacade::createNote(const QString &title,
                                  const QString &content,
                                  const QString &color,
                                  const QVariantList &imageFileUrls)
{
    NoteItem note;
    note.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    note.title = title.trimmed();
    note.content = content;
    note.color = color.isEmpty() ? QStringLiteral("#FFF59D") : color;

    for (const auto &item : imageFileUrls) {
        const QUrl url = item.canConvert<QUrl>() ? item.toUrl() : QUrl::fromLocalFile(item.toString());
        if (const auto att = m_db->addImageFromUrl(QString(), url)) {
            note.attachments.append(*att);
        }
    }

    if (!m_db->saveLocalNote(note, true)) {
        return {};
    }

    m_model->reload();
    m_sync->scheduleDebouncedSync();
    return note.id;
}

bool BackendFacade::updateNote(const QString &noteId,
                               const QString &title,
                               const QString &content,
                               const QString &color)
{
    auto existing = m_db->noteById(noteId);
    if (!existing || existing->trashed) {
        return false;
    }

    existing->title = title.trimmed();
    existing->content = content;
    if (!color.isEmpty()) {
        existing->color = color;
    }

    if (!m_db->saveLocalNote(*existing, true)) {
        return false;
    }

    m_model->reload();
    m_sync->scheduleDebouncedSync();
    return true;
}

bool BackendFacade::deleteNote(const QString &noteId)
{
    if (!m_db->markNoteTrashed(noteId, true)) {
        return false;
    }
    m_model->reload();
    m_sync->scheduleDebouncedSync();
    return true;
}

QVariantMap BackendFacade::stageImageFromUrl(const QUrl &fileUrl)
{
    const auto att = m_db->addImageFromUrl(QString(), fileUrl);
    if (!att) {
        return {};
    }
    return att->toVariantMap();
}

QVariantMap BackendFacade::attachImageToNote(const QString &noteId, const QUrl &fileUrl)
{
    auto note = m_db->noteById(noteId);
    if (!note || note->trashed) {
        return {};
    }

    const auto att = m_db->addImageFromUrl(noteId, fileUrl);
    if (!att) {
        return {};
    }

    note->attachments.append(*att);
    if (!m_db->saveLocalNote(*note, true)) {
        return {};
    }

    m_model->reload();
    m_sync->scheduleDebouncedSync();
    return att->toVariantMap();
}

bool BackendFacade::removeImageFromNote(const QString &noteId, const QString &attachmentId)
{
    if (!m_db->removeAttachment(noteId, attachmentId, true)) {
        return false;
    }
    if (auto note = m_db->noteById(noteId)) {
        m_db->saveLocalNote(*note, true);
    }
    m_model->reload();
    m_sync->scheduleDebouncedSync();
    return true;
}

void BackendFacade::syncNow()
{
    m_sync->syncNow();
}

void BackendFacade::logoutAndReset()
{
    m_auth->logout();
    m_sync->resetFolderCache();
    m_db->resetDriveLinksForLogout();
    m_model->reload();
}

} // namespace UNotes
