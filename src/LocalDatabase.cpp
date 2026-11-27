#include "LocalDatabase.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

namespace UNotes {

LocalDatabase::LocalDatabase(const QString &storageDir, QObject *parent)
    : QObject(parent)
    , m_storageDir(storageDir.isEmpty()
                       ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/u-notes")
                       : storageDir)
    , m_imagesDir(m_storageDir + QStringLiteral("/images"))
    , m_connectionName(QStringLiteral("unotes_sqlite_") + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

LocalDatabase::~LocalDatabase()
{
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

QString LocalDatabase::storageDir() const
{
    return m_storageDir;
}

QString LocalDatabase::imagesDir() const
{
    return m_imagesDir;
}

QSqlDatabase LocalDatabase::database() const
{
    return QSqlDatabase::database(m_connectionName);
}

bool LocalDatabase::initialize()
{
    QDir().mkpath(m_storageDir);
    QDir().mkpath(m_imagesDir);

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_storageDir + QStringLiteral("/unotes.db"));
    if (!db.open()) {
        qWarning("U-Notes: Failed to open SQLite database: %s", qPrintable(db.lastError().text()));
        return false;
    }

    QSqlQuery pragma(db);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
    pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL;"));

    return createTables();
}

bool LocalDatabase::createTables()
{
    QSqlQuery q(database());

    if (!q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS notes ("
            "  id TEXT PRIMARY KEY,"
            "  drive_file_id TEXT,"
            "  title TEXT NOT NULL DEFAULT '',"
            "  content TEXT NOT NULL DEFAULT '',"
            "  color TEXT NOT NULL DEFAULT '#FFF59D',"
            "  created_at TEXT NOT NULL,"
            "  updated_at TEXT NOT NULL,"
            "  remote_modified_time TEXT,"
            "  trashed INTEGER NOT NULL DEFAULT 0,"
            "  dirty INTEGER NOT NULL DEFAULT 0,"
            "  sync_status TEXT NOT NULL DEFAULT 'synced'"
            ");"))) {
        qWarning("U-Notes: Failed to create notes table: %s", qPrintable(q.lastError().text()));
        return false;
    }

    if (!q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS attachments ("
            "  id TEXT PRIMARY KEY,"
            "  note_id TEXT NOT NULL,"
            "  drive_file_id TEXT,"
            "  file_name TEXT NOT NULL,"
            "  mime_type TEXT NOT NULL,"
            "  local_path TEXT,"
            "  sort_order INTEGER NOT NULL DEFAULT 0,"
            "  dirty INTEGER NOT NULL DEFAULT 0,"
            "  trashed INTEGER NOT NULL DEFAULT 0,"
            "  FOREIGN KEY(note_id) REFERENCES notes(id) ON DELETE CASCADE"
            ");"))) {
        qWarning("U-Notes: Failed to create attachments table: %s", qPrintable(q.lastError().text()));
        return false;
    }

    if (!q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS sync_queue ("
            "  seq_id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  operation TEXT NOT NULL,"
            "  note_id TEXT NOT NULL,"
            "  attachment_id TEXT,"
            "  drive_file_id TEXT,"
            "  created_at TEXT NOT NULL,"
            "  retry_count INTEGER NOT NULL DEFAULT 0"
            ");"))) {
        qWarning("U-Notes: Failed to create sync_queue table: %s", qPrintable(q.lastError().text()));
        return false;
    }

    return true;
}

QList<NoteAttachment> LocalDatabase::loadAttachmentsForNote(const QString &noteId, bool includeTrashed) const
{
    QList<NoteAttachment> list;
    QSqlQuery q(database());
    QString sql = QStringLiteral(
        "SELECT id, note_id, drive_file_id, file_name, mime_type, local_path, sort_order, dirty, trashed "
        "FROM attachments WHERE note_id = :note_id ");
    if (!includeTrashed) {
        sql += QStringLiteral("AND trashed = 0 ");
    }
    sql += QStringLiteral("ORDER BY sort_order ASC, id ASC;");

    q.prepare(sql);
    q.bindValue(QStringLiteral(":note_id"), noteId);
    if (!q.exec()) {
        return list;
    }

    while (q.next()) {
        NoteAttachment att;
        att.id = q.value(0).toString();
        att.noteId = q.value(1).toString();
        att.driveFileId = q.value(2).toString();
        att.fileName = q.value(3).toString();
        att.mimeType = q.value(4).toString();
        att.localPath = q.value(5).toString();
        att.sortOrder = q.value(6).toInt();
        att.dirty = q.value(7).toInt() != 0;
        att.trashed = q.value(8).toInt() != 0;
        list.append(att);
    }
    return list;
}

namespace {
NoteItem noteFromQuery(const QSqlQuery &q)
{
    NoteItem note;
    note.id = q.value(0).toString();
    note.driveFileId = q.value(1).toString();
    note.title = q.value(2).toString();
    note.content = q.value(3).toString();
    note.color = q.value(4).toString();
    note.createdAt = q.value(5).toString();
    note.updatedAt = q.value(6).toString();
    note.remoteModifiedTime = q.value(7).toString();
    note.trashed = q.value(8).toInt() != 0;
    note.dirty = q.value(9).toInt() != 0;
    note.syncStatus = q.value(10).toString();
    return note;
}
} // namespace

QList<NoteItem> LocalDatabase::loadActiveNotes() const
{
    QList<NoteItem> notes;
    QSqlQuery q(database());
    if (!q.exec(QStringLiteral(
            "SELECT id, drive_file_id, title, content, color, created_at, updated_at, "
            "remote_modified_time, trashed, dirty, sync_status "
            "FROM notes WHERE trashed = 0 ORDER BY updated_at DESC;"))) {
        return notes;
    }

    while (q.next()) {
        NoteItem note = noteFromQuery(q);
        note.attachments = loadAttachmentsForNote(note.id, false);
        notes.append(note);
    }
    return notes;
}

std::optional<NoteItem> LocalDatabase::noteById(const QString &noteId) const
{
    QSqlQuery q(database());
    q.prepare(QStringLiteral(
        "SELECT id, drive_file_id, title, content, color, created_at, updated_at, "
        "remote_modified_time, trashed, dirty, sync_status "
        "FROM notes WHERE id = :id;"));
    q.bindValue(QStringLiteral(":id"), noteId);
    if (!q.exec() || !q.next()) {
        return std::nullopt;
    }
    NoteItem note = noteFromQuery(q);
    note.attachments = loadAttachmentsForNote(note.id, true);
    return note;
}

std::optional<NoteItem> LocalDatabase::noteByDriveFileId(const QString &driveFileId) const
{
    if (driveFileId.isEmpty()) {
        return std::nullopt;
    }
    QSqlQuery q(database());
    q.prepare(QStringLiteral(
        "SELECT id, drive_file_id, title, content, color, created_at, updated_at, "
        "remote_modified_time, trashed, dirty, sync_status "
        "FROM notes WHERE drive_file_id = :drive_file_id;"));
    q.bindValue(QStringLiteral(":drive_file_id"), driveFileId);
    if (!q.exec() || !q.next()) {
        return std::nullopt;
    }
    NoteItem note = noteFromQuery(q);
    note.attachments = loadAttachmentsForNote(note.id, true);
    return note;
}

std::optional<NoteAttachment> LocalDatabase::attachmentById(const QString &attachmentId) const
{
    QSqlQuery q(database());
    q.prepare(QStringLiteral(
        "SELECT id, note_id, drive_file_id, file_name, mime_type, local_path, sort_order, dirty, trashed "
        "FROM attachments WHERE id = :id;"));
    q.bindValue(QStringLiteral(":id"), attachmentId);
    if (!q.exec() || !q.next()) {
        return std::nullopt;
    }
    NoteAttachment att;
    att.id = q.value(0).toString();
    att.noteId = q.value(1).toString();
    att.driveFileId = q.value(2).toString();
    att.fileName = q.value(3).toString();
    att.mimeType = q.value(4).toString();
    att.localPath = q.value(5).toString();
    att.sortOrder = q.value(6).toInt();
    att.dirty = q.value(7).toInt() != 0;
    att.trashed = q.value(8).toInt() != 0;
    return att;
}

bool LocalDatabase::saveAttachmentRecord(const NoteAttachment &att)
{
    QSqlQuery q(database());
    q.prepare(QStringLiteral(
        "INSERT INTO attachments (id, note_id, drive_file_id, file_name, mime_type, local_path, sort_order, dirty, trashed) "
        "VALUES (:id, :note_id, :drive_file_id, :file_name, :mime_type, :local_path, :sort_order, :dirty, :trashed) "
        "ON CONFLICT(id) DO UPDATE SET "
        "  drive_file_id = COALESCE(NULLIF(excluded.drive_file_id, ''), attachments.drive_file_id),"
        "  file_name = excluded.file_name,"
        "  mime_type = excluded.mime_type,"
        "  local_path = COALESCE(NULLIF(excluded.local_path, ''), attachments.local_path),"
        "  sort_order = excluded.sort_order,"
        "  dirty = excluded.dirty,"
        "  trashed = excluded.trashed;"));
    q.bindValue(QStringLiteral(":id"), att.id);
    q.bindValue(QStringLiteral(":note_id"), att.noteId);
    q.bindValue(QStringLiteral(":drive_file_id"), att.driveFileId);
    q.bindValue(QStringLiteral(":file_name"), att.fileName);
    q.bindValue(QStringLiteral(":mime_type"), att.mimeType);
    q.bindValue(QStringLiteral(":local_path"), att.localPath);
    q.bindValue(QStringLiteral(":sort_order"), att.sortOrder);
    q.bindValue(QStringLiteral(":dirty"), att.dirty ? 1 : 0);
    q.bindValue(QStringLiteral(":trashed"), att.trashed ? 1 : 0);
    return q.exec();
}

bool LocalDatabase::saveLocalNote(NoteItem &note, bool queueSync)
{
    const QString now = currentUtcIso();
    if (note.id.isEmpty()) {
        note.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    if (note.createdAt.isEmpty()) {
        note.createdAt = now;
    }
    note.updatedAt = now;
    note.dirty = true;
    note.syncStatus = QStringLiteral("pending");

    QSqlDatabase db = database();
    db.transaction();

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO notes (id, drive_file_id, title, content, color, created_at, updated_at, remote_modified_time, trashed, dirty, sync_status) "
        "VALUES (:id, :drive_file_id, :title, :content, :color, :created_at, :updated_at, :remote_modified_time, :trashed, :dirty, :sync_status) "
        "ON CONFLICT(id) DO UPDATE SET "
        "  title = excluded.title,"
        "  content = excluded.content,"
        "  color = excluded.color,"
        "  updated_at = excluded.updated_at,"
        "  trashed = excluded.trashed,"
        "  dirty = 1,"
        "  sync_status = 'pending';"));
    q.bindValue(QStringLiteral(":id"), note.id);
    q.bindValue(QStringLiteral(":drive_file_id"), note.driveFileId);
    q.bindValue(QStringLiteral(":title"), note.title);
    q.bindValue(QStringLiteral(":content"), note.content);
    q.bindValue(QStringLiteral(":color"), note.color);
    q.bindValue(QStringLiteral(":created_at"), note.createdAt);
    q.bindValue(QStringLiteral(":updated_at"), note.updatedAt);
    q.bindValue(QStringLiteral(":remote_modified_time"), note.remoteModifiedTime);
    q.bindValue(QStringLiteral(":trashed"), note.trashed ? 1 : 0);
    q.bindValue(QStringLiteral(":dirty"), 1);
    q.bindValue(QStringLiteral(":sync_status"), note.syncStatus);

    if (!q.exec()) {
        db.rollback();
        return false;
    }

    for (int i = 0; i < note.attachments.size(); ++i) {
        note.attachments[i].noteId = note.id;
        note.attachments[i].sortOrder = i;
        if (!saveAttachmentRecord(note.attachments[i])) {
            db.rollback();
            return false;
        }
        if (queueSync && !note.attachments[i].trashed && note.attachments[i].driveFileId.isEmpty()) {
            enqueueOperation(QStringLiteral("UPLOAD_IMAGE"), note.id, note.attachments[i].id);
        }
    }

    if (queueSync) {
        enqueueOperation(QStringLiteral("UPSERT_NOTE"), note.id, QString(), note.driveFileId);
    }

    return db.commit();
}

bool LocalDatabase::upsertRemoteNote(const NoteItem &remoteNote)
{
    QSqlDatabase db = database();
    db.transaction();

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO notes (id, drive_file_id, title, content, color, created_at, updated_at, remote_modified_time, trashed, dirty, sync_status) "
        "VALUES (:id, :drive_file_id, :title, :content, :color, :created_at, :updated_at, :remote_modified_time, :trashed, 0, 'synced') "
        "ON CONFLICT(id) DO UPDATE SET "
        "  drive_file_id = excluded.drive_file_id,"
        "  title = excluded.title,"
        "  content = excluded.content,"
        "  color = excluded.color,"
        "  created_at = excluded.created_at,"
        "  updated_at = excluded.updated_at,"
        "  remote_modified_time = excluded.remote_modified_time,"
        "  trashed = excluded.trashed,"
        "  dirty = 0,"
        "  sync_status = 'synced';"));
    q.bindValue(QStringLiteral(":id"), remoteNote.id);
    q.bindValue(QStringLiteral(":drive_file_id"), remoteNote.driveFileId);
    q.bindValue(QStringLiteral(":title"), remoteNote.title);
    q.bindValue(QStringLiteral(":content"), remoteNote.content);
    q.bindValue(QStringLiteral(":color"), remoteNote.color);
    q.bindValue(QStringLiteral(":created_at"), remoteNote.createdAt);
    q.bindValue(QStringLiteral(":updated_at"), remoteNote.updatedAt);
    q.bindValue(QStringLiteral(":remote_modified_time"), remoteNote.remoteModifiedTime);
    q.bindValue(QStringLiteral(":trashed"), remoteNote.trashed ? 1 : 0);

    if (!q.exec()) {
        db.rollback();
        return false;
    }

    // Mark local attachments not present in remote note as trashed, preserve local_path if matching
    const auto existingAtts = loadAttachmentsForNote(remoteNote.id, true);
    for (const auto &existing : existingAtts) {
        bool stillExists = false;
        for (const auto &remoteAtt : remoteNote.attachments) {
            if (remoteAtt.id == existing.id) {
                stillExists = true;
                break;
            }
        }
        if (!stillExists && !existing.trashed) {
            QSqlQuery trashAtt(db);
            trashAtt.prepare(QStringLiteral("UPDATE attachments SET trashed = 1, dirty = 0 WHERE id = :id;"));
            trashAtt.bindValue(QStringLiteral(":id"), existing.id);
            trashAtt.exec();
        }
    }

    for (const auto &remoteAtt : remoteNote.attachments) {
        NoteAttachment copy = remoteAtt;
        copy.noteId = remoteNote.id;
        copy.dirty = false;
        copy.trashed = remoteNote.trashed;
        if (!saveAttachmentRecord(copy)) {
            db.rollback();
            return false;
        }
    }

    return db.commit();
}

bool LocalDatabase::markNoteTrashed(const QString &noteId, bool queueSync)
{
    const auto existing = noteById(noteId);
    if (!existing) {
        return false;
    }

    QSqlDatabase db = database();
    db.transaction();

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "UPDATE notes SET trashed = 1, dirty = :dirty, updated_at = :updated_at, sync_status = :status WHERE id = :id;"));
    q.bindValue(QStringLiteral(":dirty"), queueSync ? 1 : 0);
    q.bindValue(QStringLiteral(":updated_at"), currentUtcIso());
    q.bindValue(QStringLiteral(":status"), queueSync ? QStringLiteral("pending") : QStringLiteral("synced"));
    q.bindValue(QStringLiteral(":id"), noteId);
    if (!q.exec()) {
        db.rollback();
        return false;
    }

    QSqlQuery qAtt(db);
    qAtt.prepare(QStringLiteral("UPDATE attachments SET trashed = 1 WHERE note_id = :note_id;"));
    qAtt.bindValue(QStringLiteral(":note_id"), noteId);
    qAtt.exec();

    if (queueSync) {
        for (const auto &att : existing->attachments) {
            if (!att.driveFileId.isEmpty() && !att.trashed) {
                enqueueOperation(QStringLiteral("TRASH_IMAGE"), noteId, att.id, att.driveFileId);
            }
        }
        if (!existing->driveFileId.isEmpty()) {
            enqueueOperation(QStringLiteral("TRASH_NOTE"), noteId, QString(), existing->driveFileId);
        }
    }

    return db.commit();
}

bool LocalDatabase::deleteNotePermanently(const QString &noteId)
{
    const auto existing = noteById(noteId);
    if (existing) {
        for (const auto &att : existing->attachments) {
            if (!att.localPath.isEmpty()) {
                QFile::remove(att.localPath);
            }
        }
    }
    QSqlQuery q(database());
    q.prepare(QStringLiteral("DELETE FROM notes WHERE id = :id;"));
    q.bindValue(QStringLiteral(":id"), noteId);
    return q.exec();
}

std::optional<NoteAttachment> LocalDatabase::addImageFromUrl(const QString &noteId, const QUrl &sourceUrl)
{
    const QString sourcePath = sourceUrl.isLocalFile() ? sourceUrl.toLocalFile() : sourceUrl.toString();
    QFileInfo fi(sourcePath);
    if (!fi.exists() || !fi.isFile()) {
        return std::nullopt;
    }

    QString ext = fi.suffix().toLower();
    if (ext.isEmpty()) {
        ext = QStringLiteral("png");
    }
    const QString attId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString fileName = QStringLiteral("img_%1.%2").arg(attId, ext);
    const QString destPath = m_imagesDir + QStringLiteral("/") + fileName;

    QDir().mkpath(m_imagesDir);
    if (!QFile::copy(sourcePath, destPath)) {
        return std::nullopt;
    }

    NoteAttachment att;
    att.id = attId;
    att.noteId = noteId;
    att.fileName = fileName;
    att.mimeType = mimeTypeForFileName(fileName);
    att.localPath = destPath;
    att.dirty = true;
    att.trashed = false;

    if (!noteId.isEmpty() && noteById(noteId).has_value()) {
        const auto existing = loadAttachmentsForNote(noteId, true);
        att.sortOrder = existing.size();
        if (!saveAttachmentRecord(att)) {
            QFile::remove(destPath);
            return std::nullopt;
        }
    }

    return att;
}

bool LocalDatabase::removeAttachment(const QString &noteId, const QString &attachmentId, bool queueSync)
{
    const auto att = attachmentById(attachmentId);
    if (!att || att->noteId != noteId) {
        return false;
    }

    QSqlQuery q(database());
    q.prepare(QStringLiteral("UPDATE attachments SET trashed = 1, dirty = :dirty WHERE id = :id;"));
    q.bindValue(QStringLiteral(":dirty"), queueSync ? 1 : 0);
    q.bindValue(QStringLiteral(":id"), attachmentId);
    if (!q.exec()) {
        return false;
    }

    if (queueSync && !att->driveFileId.isEmpty()) {
        enqueueOperation(QStringLiteral("TRASH_IMAGE"), noteId, attachmentId, att->driveFileId);
    }
    return true;
}

bool LocalDatabase::updateAttachmentLocalPath(const QString &attachmentId, const QString &localPath)
{
    QSqlQuery q(database());
    q.prepare(QStringLiteral("UPDATE attachments SET local_path = :local_path WHERE id = :id;"));
    q.bindValue(QStringLiteral(":local_path"), localPath);
    q.bindValue(QStringLiteral(":id"), attachmentId);
    return q.exec();
}

bool LocalDatabase::setAttachmentDriveFileId(const QString &attachmentId, const QString &driveFileId)
{
    QSqlQuery q(database());
    q.prepare(QStringLiteral("UPDATE attachments SET drive_file_id = :drive_file_id, dirty = 0 WHERE id = :id;"));
    q.bindValue(QStringLiteral(":drive_file_id"), driveFileId);
    q.bindValue(QStringLiteral(":id"), attachmentId);
    return q.exec();
}

bool LocalDatabase::setNoteSyncCompleted(const QString &noteId, const QString &driveFileId, const QString &remoteModifiedTime)
{
    QSqlQuery q(database());
    q.prepare(QStringLiteral(
        "UPDATE notes SET drive_file_id = :drive_file_id, remote_modified_time = :remote_modified_time, "
        "dirty = 0, sync_status = 'synced' WHERE id = :id;"));
    q.bindValue(QStringLiteral(":drive_file_id"), driveFileId);
    q.bindValue(QStringLiteral(":remote_modified_time"), remoteModifiedTime);
    q.bindValue(QStringLiteral(":id"), noteId);
    return q.exec();
}

bool LocalDatabase::setNoteSyncError(const QString &noteId)
{
    QSqlQuery q(database());
    q.prepare(QStringLiteral("UPDATE notes SET sync_status = 'error' WHERE id = :id;"));
    q.bindValue(QStringLiteral(":id"), noteId);
    return q.exec();
}

bool LocalDatabase::enqueueOperation(const QString &operation,
                                     const QString &noteId,
                                     const QString &attachmentId,
                                     const QString &driveFileId)
{
    QSqlDatabase db = database();
    // Avoid duplicate queued operations for the same target
    QSqlQuery del(db);
    del.prepare(QStringLiteral(
        "DELETE FROM sync_queue WHERE operation = :op AND note_id = :note_id AND COALESCE(attachment_id, '') = :att_id;"));
    del.bindValue(QStringLiteral(":op"), operation);
    del.bindValue(QStringLiteral(":note_id"), noteId);
    del.bindValue(QStringLiteral(":att_id"), attachmentId);
    del.exec();

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO sync_queue (operation, note_id, attachment_id, drive_file_id, created_at, retry_count) "
        "VALUES (:op, :note_id, :att_id, :drive_file_id, :created_at, 0);"));
    q.bindValue(QStringLiteral(":op"), operation);
    q.bindValue(QStringLiteral(":note_id"), noteId);
    q.bindValue(QStringLiteral(":att_id"), attachmentId);
    q.bindValue(QStringLiteral(":drive_file_id"), driveFileId);
    q.bindValue(QStringLiteral(":created_at"), currentUtcIso());
    return q.exec();
}

QList<SyncQueueEntry> LocalDatabase::pendingOperations() const
{
    QList<SyncQueueEntry> list;
    QSqlQuery q(database());
    if (!q.exec(QStringLiteral(
            "SELECT seq_id, operation, note_id, attachment_id, drive_file_id, created_at, retry_count "
            "FROM sync_queue "
            "ORDER BY CASE operation "
            "  WHEN 'UPLOAD_IMAGE' THEN 1 "
            "  WHEN 'UPSERT_NOTE' THEN 2 "
            "  WHEN 'TRASH_IMAGE' THEN 3 "
            "  WHEN 'TRASH_NOTE' THEN 4 "
            "  ELSE 5 END, seq_id ASC;"))) {
        return list;
    }

    while (q.next()) {
        SyncQueueEntry entry;
        entry.seqId = q.value(0).toLongLong();
        entry.operation = q.value(1).toString();
        entry.noteId = q.value(2).toString();
        entry.attachmentId = q.value(3).toString();
        entry.driveFileId = q.value(4).toString();
        entry.createdAt = q.value(5).toString();
        entry.retryCount = q.value(6).toInt();
        list.append(entry);
    }
    return list;
}

bool LocalDatabase::removeQueueEntry(qint64 seqId)
{
    QSqlQuery q(database());
    q.prepare(QStringLiteral("DELETE FROM sync_queue WHERE seq_id = :seq_id;"));
    q.bindValue(QStringLiteral(":seq_id"), seqId);
    return q.exec();
}

bool LocalDatabase::incrementRetryCount(qint64 seqId)
{
    QSqlQuery q(database());
    q.prepare(QStringLiteral("UPDATE sync_queue SET retry_count = retry_count + 1 WHERE seq_id = :seq_id;"));
    q.bindValue(QStringLiteral(":seq_id"), seqId);
    return q.exec();
}

bool LocalDatabase::resetDriveLinksForLogout()
{
    QSqlDatabase db = database();
    db.transaction();
    QSqlQuery q1(db);
    q1.exec(QStringLiteral("DELETE FROM sync_queue;"));
    QSqlQuery q2(db);
    q2.exec(QStringLiteral("UPDATE notes SET drive_file_id = '', remote_modified_time = '', dirty = 1, sync_status = 'local';"));
    QSqlQuery q3(db);
    q3.exec(QStringLiteral("UPDATE attachments SET drive_file_id = '', dirty = 1;"));
    return db.commit();
}

} // namespace UNotes
