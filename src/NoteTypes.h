#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace UNotes {

struct NoteAttachment {
    QString id;
    QString noteId;
    QString driveFileId;
    QString fileName;
    QString mimeType;
    QString localPath;
    int sortOrder = 0;
    bool dirty = false;
    bool trashed = false;

    QVariantMap toVariantMap() const
    {
        return {
            {QStringLiteral("id"), id},
            {QStringLiteral("noteId"), noteId},
            {QStringLiteral("driveFileId"), driveFileId},
            {QStringLiteral("fileName"), fileName},
            {QStringLiteral("mimeType"), mimeType},
            {QStringLiteral("localPath"), localPath},
            {QStringLiteral("sortOrder"), sortOrder},
            {QStringLiteral("trashed"), trashed},
        };
    }
};

struct NoteItem {
    QString id;
    QString driveFileId;
    QString title;
    QString content;
    QString color = QStringLiteral("#FFF59D");
    QString createdAt;
    QString updatedAt;
    QString remoteModifiedTime;
    bool trashed = false;
    bool dirty = false;
    QString syncStatus = QStringLiteral("synced");
    QList<NoteAttachment> attachments;

    QString previewImagePath() const
    {
        for (const auto &att : attachments) {
            if (!att.trashed && !att.localPath.isEmpty()) {
                return att.localPath;
            }
        }
        return {};
    }

    QVariantMap toVariantMap() const
    {
        QVariantList imageList;
        for (const auto &att : attachments) {
            if (!att.trashed) {
                imageList.append(att.toVariantMap());
            }
        }
        return {
            {QStringLiteral("id"), id},
            {QStringLiteral("driveFileId"), driveFileId},
            {QStringLiteral("title"), title},
            {QStringLiteral("content"), content},
            {QStringLiteral("color"), color},
            {QStringLiteral("createdAt"), createdAt},
            {QStringLiteral("updatedAt"), updatedAt},
            {QStringLiteral("syncStatus"), syncStatus},
            {QStringLiteral("previewImagePath"), previewImagePath()},
            {QStringLiteral("images"), imageList},
        };
    }
};

struct SyncQueueEntry {
    qint64 seqId = 0;
    QString operation; // UPLOAD_IMAGE, UPSERT_NOTE, TRASH_IMAGE, TRASH_NOTE
    QString noteId;
    QString attachmentId;
    QString driveFileId;
    QString createdAt;
    int retryCount = 0;
};

struct DriveFileMetadata {
    QString id;
    QString name;
    QString mimeType;
    QString modifiedTime;
    bool trashed = false;
    qint64 size = 0;
};

inline QString currentUtcIso()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
}

inline QString mimeTypeForFileName(const QString &fileName)
{
    const QString lower = fileName.toLower();
    if (lower.endsWith(QStringLiteral(".png"))) {
        return QStringLiteral("image/png");
    }
    if (lower.endsWith(QStringLiteral(".webp"))) {
        return QStringLiteral("image/webp");
    }
    if (lower.endsWith(QStringLiteral(".gif"))) {
        return QStringLiteral("image/gif");
    }
    return QStringLiteral("image/jpeg");
}

inline QByteArray serializeNoteToDriveJson(const NoteItem &note)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("schemaVersion"), 1);
    obj.insert(QStringLiteral("id"), note.id);
    obj.insert(QStringLiteral("title"), note.title);
    obj.insert(QStringLiteral("content"), note.content);
    obj.insert(QStringLiteral("color"), note.color);
    obj.insert(QStringLiteral("createdAt"), note.createdAt);
    obj.insert(QStringLiteral("updatedAt"), note.updatedAt);

    QJsonArray imagesArray;
    for (const auto &att : note.attachments) {
        if (att.trashed) {
            continue;
        }
        QJsonObject imgObj;
        imgObj.insert(QStringLiteral("id"), att.id);
        imgObj.insert(QStringLiteral("driveFileId"), att.driveFileId);
        imgObj.insert(QStringLiteral("fileName"), att.fileName);
        imgObj.insert(QStringLiteral("mimeType"), att.mimeType);
        imagesArray.append(imgObj);
    }
    obj.insert(QStringLiteral("images"), imagesArray);

    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

inline bool parseNoteFromDriveJson(const QByteArray &jsonData, const DriveFileMetadata &meta, NoteItem &outNote)
{
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(jsonData, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }
    const QJsonObject obj = doc.object();
    const QString id = obj.value(QStringLiteral("id")).toString();
    if (id.isEmpty()) {
        return false;
    }

    outNote.id = id;
    outNote.driveFileId = meta.id;
    outNote.title = obj.value(QStringLiteral("title")).toString();
    outNote.content = obj.value(QStringLiteral("content")).toString();
    outNote.color = obj.value(QStringLiteral("color")).toString(QStringLiteral("#FFF59D"));
    outNote.createdAt = obj.value(QStringLiteral("createdAt")).toString(meta.modifiedTime);
    outNote.updatedAt = obj.value(QStringLiteral("updatedAt")).toString(meta.modifiedTime);
    outNote.remoteModifiedTime = meta.modifiedTime;
    outNote.trashed = meta.trashed;
    outNote.dirty = false;
    outNote.syncStatus = QStringLiteral("synced");
    outNote.attachments.clear();

    const QJsonArray imagesArray = obj.value(QStringLiteral("images")).toArray();
    int order = 0;
    for (const auto &val : imagesArray) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject imgObj = val.toObject();
        NoteAttachment att;
        att.id = imgObj.value(QStringLiteral("id")).toString();
        att.noteId = outNote.id;
        att.driveFileId = imgObj.value(QStringLiteral("driveFileId")).toString();
        att.fileName = imgObj.value(QStringLiteral("fileName")).toString();
        att.mimeType = imgObj.value(QStringLiteral("mimeType")).toString(mimeTypeForFileName(att.fileName));
        att.sortOrder = order++;
        att.dirty = false;
        att.trashed = false;
        if (!att.id.isEmpty() && !att.fileName.isEmpty()) {
            outNote.attachments.append(att);
        }
    }
    return true;
}

} // namespace UNotes
