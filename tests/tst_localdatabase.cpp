#include "LocalDatabase.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace UNotes;

class TestLocalDatabase : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void testNoteCrudAndQueue()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        LocalDatabase db(dir.path());
        QVERIFY(db.initialize());

        NoteItem note;
        note.title = QStringLiteral("Shopping List");
        note.content = QStringLiteral("Milk, Eggs");
        note.color = QStringLiteral("#C8E6C9");
        QVERIFY(db.saveLocalNote(note, true));
        QVERIFY(!note.id.isEmpty());

        const auto active = db.loadActiveNotes();
        QCOMPARE(active.size(), 1);
        QCOMPARE(active.first().title, QStringLiteral("Shopping List"));
        QCOMPARE(active.first().syncStatus, QStringLiteral("pending"));

        const auto queue = db.pendingOperations();
        QCOMPARE(queue.size(), 1);
        QCOMPARE(queue.first().operation, QStringLiteral("UPSERT_NOTE"));
        QCOMPARE(queue.first().noteId, note.id);

        // Mark synced and add an image attachment
        QVERIFY(db.setNoteSyncCompleted(note.id, QStringLiteral("drive-note-1"), QStringLiteral("2026-11-26T20:00:00Z")));
        QVERIFY(db.removeQueueEntry(queue.first().seqId));

        const QString srcImgPath = dir.path() + QStringLiteral("/sample.png");
        QFile imgFile(srcImgPath);
        QVERIFY(imgFile.open(QIODevice::WriteOnly));
        imgFile.write("PNG_BYTES");
        imgFile.close();

        const auto att = db.addImageFromUrl(note.id, QUrl::fromLocalFile(srcImgPath));
        QVERIFY(att.has_value());
        QVERIFY(QFile::exists(att->localPath));
        QCOMPARE(att->mimeType, QStringLiteral("image/png"));

        auto reloaded = db.noteById(note.id);
        QVERIFY(reloaded.has_value());
        reloaded->attachments.append(*att);
        QVERIFY(db.saveLocalNote(*reloaded, true));

        const auto queueAfterImg = db.pendingOperations();
        QCOMPARE(queueAfterImg.size(), 2);
        QCOMPARE(queueAfterImg.at(0).operation, QStringLiteral("UPLOAD_IMAGE"));
        QCOMPARE(queueAfterImg.at(1).operation, QStringLiteral("UPSERT_NOTE"));

        QVERIFY(db.setAttachmentDriveFileId(att->id, QStringLiteral("drive-img-1")));
        QVERIFY(db.markNoteTrashed(note.id, true));
        QCOMPARE(db.loadActiveNotes().size(), 0);

        const auto trashQueue = db.pendingOperations();
        bool hasTrashImg = false;
        bool hasTrashNote = false;
        for (const auto &entry : trashQueue) {
            if (entry.operation == QStringLiteral("TRASH_IMAGE") && entry.driveFileId == QStringLiteral("drive-img-1")) {
                hasTrashImg = true;
            }
            if (entry.operation == QStringLiteral("TRASH_NOTE") && entry.driveFileId == QStringLiteral("drive-note-1")) {
                hasTrashNote = true;
            }
        }
        QVERIFY(hasTrashImg);
        QVERIFY(hasTrashNote);
    }
};

QTEST_MAIN(TestLocalDatabase)
#include "tst_localdatabase.moc"
