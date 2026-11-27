.pragma library
.import QtQuick.LocalStorage as Sql

function _db() {
    var db = Sql.LocalStorage.openDatabaseSync(
        "UNotesLocalCache",
        "1.0",
        "U-Notes Local Notes Cache",
        2000000
    );
    db.transaction(function(tx) {
        tx.executeSql(
            "CREATE TABLE IF NOT EXISTS notes (" +
            "  id TEXT PRIMARY KEY," +
            "  title TEXT NOT NULL DEFAULT ''," +
            "  content TEXT NOT NULL DEFAULT ''," +
            "  color TEXT NOT NULL DEFAULT '#FFF59D'," +
            "  created_at TEXT NOT NULL," +
            "  updated_at TEXT NOT NULL," +
            "  images_json TEXT NOT NULL DEFAULT '[]'" +
            ")"
        );

        // Migrate existing databases created before images_json was added
        var info = tx.executeSql("PRAGMA table_info(notes)");
        var hasImagesCol = false;
        for (var i = 0; i < info.rows.length; i++) {
            if (info.rows.item(i).name === "images_json") {
                hasImagesCol = true;
                break;
            }
        }
        if (!hasImagesCol) {
            tx.executeSql("ALTER TABLE notes ADD COLUMN images_json TEXT NOT NULL DEFAULT '[]'");
        }

        tx.executeSql(
            "CREATE TABLE IF NOT EXISTS meta (" +
            "  key TEXT PRIMARY KEY," +
            "  value TEXT NOT NULL DEFAULT ''" +
            ")"
        );
    });
    return db;
}

function isMigratedToBackend() {
    var migrated = false;
    var db = _db();
    db.readTransaction(function(tx) {
        var rs = tx.executeSql("SELECT value FROM meta WHERE key = 'migrated_to_backend'");
        if (rs.rows.length > 0 && rs.rows.item(0).value === "1") {
            migrated = true;
        }
    });
    return migrated;
}

function markMigratedToBackend() {
    var db = _db();
    db.transaction(function(tx) {
        tx.executeSql("INSERT OR REPLACE INTO meta (key, value) VALUES ('migrated_to_backend', '1')");
    });
}

function ensureInitialized() {
    _db();
}

function generateId(prefix) {
    return (prefix || "note_") + Date.now() + "_" + Math.floor(Math.random() * 1000000);
}

function toStringArray(val) {
    var out = [];
    if (!val || typeof val === "string") {
        return out;
    }
    if (typeof val.length === "number") {
        for (var i = 0; i < val.length; i++) {
            if (val[i] !== undefined && val[i] !== null) {
                var s = String(val[i]);
                if (s !== "") {
                    out.push(s);
                }
            }
        }
    }
    return out;
}

function parseImagesJson(raw) {
    if (!raw || raw === "") {
        return [];
    }
    try {
        var parsed = JSON.parse(raw);
        return toStringArray(parsed);
    } catch (e) {
        return [];
    }
}

function loadNotes() {
    var items = [];
    var db = _db();
    db.readTransaction(function(tx) {
        var rs = tx.executeSql(
            "SELECT id, title, content, color, created_at, updated_at, images_json " +
            "FROM notes ORDER BY updated_at DESC"
        );
        for (var i = 0; i < rs.rows.length; i++) {
            var row = rs.rows.item(i);
            var images = parseImagesJson(row.images_json);
            items.push({
                id: row.id,
                title: row.title,
                content: row.content,
                color: row.color,
                createdAt: row.created_at,
                updatedAt: row.updated_at,
                images: images,
                previewImagePath: images.length > 0 ? images[0] : ""
            });
        }
    });
    return items;
}

function saveNote(note) {
    var now = new Date().toISOString();
    var id = (note.id && note.id !== "") ? note.id : generateId("note_");
    var createdAt = (note.createdAt && note.createdAt !== "") ? note.createdAt : now;
    var color = (note.color && note.color !== "") ? note.color : "#FFF59D";
    var title = note.title ? note.title.trim() : "";
    var content = note.content ? note.content : "";
    var images = toStringArray(note.images);
    var imagesJson = JSON.stringify(images);

    var db = _db();
    db.transaction(function(tx) {
        tx.executeSql(
            "INSERT OR REPLACE INTO notes (id, title, content, color, created_at, updated_at, images_json) " +
            "VALUES (?, ?, ?, ?, ?, ?, ?)",
            [id, title, content, color, createdAt, now, imagesJson]
        );
    });

    return {
        id: id,
        title: title,
        content: content,
        color: color,
        createdAt: createdAt,
        updatedAt: now,
        images: images,
        previewImagePath: images.length > 0 ? images[0] : ""
    };
}

function deleteNote(noteId) {
    if (!noteId || noteId === "") {
        return;
    }
    var db = _db();
    db.transaction(function(tx) {
        tx.executeSql("DELETE FROM notes WHERE id = ?", [noteId]);
    });
}
