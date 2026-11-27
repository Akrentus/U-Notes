#include "DriveClient.h"
#include "LocalDatabase.h"
#include "SyncEngine.h"

#include <QMap>
#include <QTemporaryDir>
#include <QtTest>

using namespace UNotes;

class MockDriveClient : public IDriveClient
{
    Q_OBJECT
public:
    using IDriveClient::IDriveClient;

    QString folderId;
    int folderCreates = 0;
    QMap<QString, DriveFileMetadata> filesMeta;
    QMap<QString, QByteArray> filesContent;
    int nextId = 1;

    void fetchUserInfo(std::function<void(const DriveUserInfo &, const QString &)> callback) override
    {
        callback(DriveUserInfo{QStringLiteral("Test User"), QStringLiteral("test@example.com")}, QString());
    }

    void findFolder(const QString &, std::function<void(const QString &, const QString &)> callback) override
    {
        callback(folderId, QString());
    }

    void createFolder(const QString &, std::function<void(const QString &, const QString &)> callback) override
    {
        folderCreates++;
        folderId = QStringLiteral("folder-unotes-1");
        callback(folderId, QString());
    }

    void listFiles(const QString &,
                   const QString &,
                   std::function<void(const QList<DriveFileMetadata> &, const QString &, const QString &)> callback) override
    {
        callback(filesMeta.values(), QString(), QString());
    }

    void downloadFile(const QString &fileId, std::function<void(const QByteArray &, const QString &)> callback) override
    {
        if (!filesContent.contains(fileId)) {
            callback(QByteArray(), QStringLiteral("Not found"));
            return;
        }
        callback(filesContent.value(fileId), QString());
    }

    void uploadMultipartFile(const QString &existingFileId,
                             const QString &fileName,
                             const QString &,
                             const QString &mimeType,
                             const QByteArray &data,
                             std::function<void(const DriveFileMetadata &, const QString &)> callback) override
    {
        const QString id = existingFileId.isEmpty() ? QStringLiteral("drive-file-%1").arg(nextId++) : existingFileId;
        DriveFileMetadata meta;
        meta.id = id;
        meta.name = fileName;
        meta.mimeType = mimeType;
        meta.modifiedTime = QStringLiteral("2026-11-26T21:00:00Z");
        meta.trashed = false;
        filesMeta.insert(id, meta);
        filesContent.insert(id, data);
        callback(meta, QString());
    }

    void trashFile(const QString &fileId, std::function<void(const QString &)> callback) override
    {
        if (filesMeta.contains(fileId)) {
            filesMeta[fileId].trashed = true;
        }
        callback(QString());
    }
};

class TestSyncEngine : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void testNoteSerializationRoundTrip()
    {
        NoteItem original;
        original.id = QStringLiteral("note-1");
        original.title = QStringLiteral("Hello");
        original.content = QStringLiteral("World");
        original.color = QStringLiteral("#BBDEFB");
        original.createdAt = QStringLiteral("2026-11-26T10:00:00Z");
        original.updatedAt = QStringLiteral("2026-11-26T11:00:00Z");
        NoteAttachment att;
        att.id = QStringLiteral("att-1");
        att.driveFileId = QStringLiteral("drv-img-1");
        att.fileName = QStringLiteral("img_1.jpg");
        att.mimeType = QStringLiteral("image/jpeg");
        original.attachments.append(att);

        const QByteArray json = serializeNoteToDriveJson(original);
        DriveFileMetadata meta;
        meta.id = QStringLiteral("drv-note-1");
        meta.modifiedTime = QStringLiteral("2026-11-26T11:00:05Z");

        NoteItem decoded;
        QVERIFY(parseNoteFromDriveJson(json, meta, decoded));
        QCOMPARE(decoded.id, original.id);
        QCOMPARE(decoded.driveFileId, QStringLiteral("drv-note-1"));
        QCOMPARE(decoded.title, original.title);
        QCOMPARE(decoded.attachments.size(), 1);
        QCOMPARE(decoded.attachments.first().driveFileId, QStringLiteral("drv-img-1"));
    }

    void testConflictResolutionLww()
    {
        NoteItem local;
        local.id = QStringLiteral("n1");
        local.updatedAt = QStringLiteral("2026-11-26T12:00:00Z");
        local.remoteModifiedTime = QStringLiteral("2026-11-26T10:00:00Z");
        local.dirty = true;

        NoteItem remote = local;
        remote.dirty = false;
        remote.updatedAt = QStringLiteral("2026-11-26T11:00:00Z");

        DriveFileMetadata remoteMeta;
        remoteMeta.id = QStringLiteral("drv-1");
        remoteMeta.modifiedTime = QStringLiteral("2026-11-26T11:00:00Z");

        QCOMPARE(SyncEngine::resolveConflict(local, remote, remoteMeta), ConflictResolution::KeepLocal);

        remote.updatedAt = QStringLiteral("2026-11-26T13:00:00Z");
        remoteMeta.modifiedTime = QStringLiteral("2026-11-26T13:00:00Z");
        QCOMPARE(SyncEngine::resolveConflict(local, remote, remoteMeta), ConflictResolution::ApplyRemote);

        remoteMeta.trashed = true;
        local.dirty = false;
        QCOMPARE(SyncEngine::resolveConflict(local, remote, remoteMeta), ConflictResolution::DeleteLocal);
    }

    void testFullSyncUploadAndRemoteDownload()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        LocalDatabase db(dir.path());
        QVERIFY(db.initialize());
        MockDriveClient mockDrive;

        // Seed a remote note with an image on Drive before sync
        NoteItem remoteNote;
        remoteNote.id = QStringLiteral("remote-note-uuid");
        remoteNote.title = QStringLiteral("From Cloud");
        remoteNote.content = QStringLiteral("Synced down");
        remoteNote.color = QStringLiteral("#E1BEE7");
        remoteNote.createdAt = QStringLiteral("2026-11-26T09:00:00Z");
        remoteNote.updatedAt = QStringLiteral("2026-11-26T09:00:00Z");
        NoteAttachment remoteAtt;
        remoteAtt.id = QStringLiteral("remote-att-1");
        remoteAtt.driveFileId = QStringLiteral("drv-remote-img");
        remoteAtt.fileName = QStringLiteral("cloud_pic.png");
        remoteAtt.mimeType = QStringLiteral("image/png");
        remoteNote.attachments.append(remoteAtt);

        DriveFileMetadata remoteJsonMeta;
        remoteJsonMeta.id = QStringLiteral("drv-remote-note");
        remoteJsonMeta.name = QStringLiteral("note_remote-note-uuid.json");
        remoteJsonMeta.mimeType = QStringLiteral("application/json");
        remoteJsonMeta.modifiedTime = QStringLiteral("2026-11-26T09:00:00Z");
        mockDrive.filesMeta.insert(remoteJsonMeta.id, remoteJsonMeta);
        mockDrive.filesContent.insert(remoteJsonMeta.id, serializeNoteToDriveJson(remoteNote));
        mockDrive.filesContent.insert(QStringLiteral("drv-remote-img"), QByteArray("FAKE_PNG_DATA"));

        // Create a local note to upload
        NoteItem localNote;
        localNote.id = QStringLiteral("local-note-uuid");
        localNote.title = QStringLiteral("Local Draft");
        localNote.content = QStringLiteral("Should upload");
        QVERIFY(db.saveLocalNote(localNote, true));

        SyncEngine engine(&db, &mockDrive, nullptr, false);
        engine.syncNow();

        QCOMPARE(mockDrive.folderCreates, 1);
        QCOMPARE(db.pendingOperations().size(), 0);

        const auto active = db.loadActiveNotes();
        QCOMPARE(active.size(), 2);

        const auto downloaded = db.noteById(QStringLiteral("remote-note-uuid"));
        QVERIFY(downloaded.has_value());
        QCOMPARE(downloaded->title, QStringLiteral("From Cloud"));
        QCOMPARE(downloaded->attachments.size(), 1);
        QVERIFY(QFile::exists(downloaded->attachments.first().localPath));
    }
};

QTEST_MAIN(TestSyncEngine)
#include "tst_syncengine.moc"
