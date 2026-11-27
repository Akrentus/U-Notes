#pragma once

#include "LocalDatabase.h"
#include "NoteTypes.h"

#include <QAbstractListModel>

namespace UNotes {

/**
 * @brief Grid model exposing the fixed "ADD NOTE" card (row 0) followed by active notes.
 */
class NotesModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int noteCount READ noteCount NOTIFY countChanged)

public:
    enum Roles {
        IsAddCardRole = Qt::UserRole + 1,
        NoteIdRole,
        TitleRole,
        ContentRole,
        ColorRole,
        CreatedAtRole,
        UpdatedAtRole,
        PreviewImagePathRole,
        ImagesRole,
        SyncStatusRole,
    };
    Q_ENUM(Roles)

    explicit NotesModel(LocalDatabase *db, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int noteCount() const;
    Q_INVOKABLE void reload();

Q_SIGNALS:
    void countChanged();

private:
    LocalDatabase *m_db = nullptr;
    QList<NoteItem> m_notes;
};

} // namespace UNotes
