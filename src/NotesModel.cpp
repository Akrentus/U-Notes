#include "NotesModel.h"

namespace UNotes {

NotesModel::NotesModel(LocalDatabase *db, QObject *parent)
    : QAbstractListModel(parent)
    , m_db(db)
{
    reload();
}

int NotesModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return 1 + m_notes.size();
}

int NotesModel::noteCount() const
{
    return m_notes.size();
}

QVariant NotesModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }

    if (index.row() == 0) {
        switch (role) {
        case IsAddCardRole:
            return true;
        case NoteIdRole:
            return QString();
        case TitleRole:
            return QStringLiteral("ADD NOTE");
        default:
            return {};
        }
    }

    const NoteItem &note = m_notes.at(index.row() - 1);
    switch (role) {
    case IsAddCardRole:
        return false;
    case NoteIdRole:
        return note.id;
    case TitleRole:
        return note.title;
    case ContentRole:
        return note.content;
    case ColorRole:
        return note.color;
    case CreatedAtRole:
        return note.createdAt;
    case UpdatedAtRole:
        return note.updatedAt;
    case PreviewImagePathRole:
        return note.previewImagePath();
    case ImagesRole: {
        QVariantList images;
        for (const auto &att : note.attachments) {
            if (!att.trashed) {
                images.append(att.toVariantMap());
            }
        }
        return images;
    }
    case SyncStatusRole:
        return note.syncStatus;
    default:
        return {};
    }
}

QHash<int, QByteArray> NotesModel::roleNames() const
{
    return {
        {IsAddCardRole, "isAddCard"},
        {NoteIdRole, "noteId"},
        {TitleRole, "title"},
        {ContentRole, "content"},
        {ColorRole, "noteColor"},
        {CreatedAtRole, "createdAt"},
        {UpdatedAtRole, "updatedAt"},
        {PreviewImagePathRole, "previewImagePath"},
        {ImagesRole, "images"},
        {SyncStatusRole, "syncStatus"},
    };
}

void NotesModel::reload()
{
    beginResetModel();
    m_notes = m_db ? m_db->loadActiveNotes() : QList<NoteItem>{};
    endResetModel();
    Q_EMIT countChanged();
}

} // namespace UNotes
