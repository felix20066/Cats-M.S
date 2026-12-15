#pragma once

#include <QAbstractListModel>
#include <QStringList>
#include <QVariantList>
#include <QVector>

#include "TrackModel.h"

struct PlaylistEntry {
    QString name;
    QStringList urls;
};

class PlaylistModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY playlistsChanged)
    Q_PROPERTY(QStringList names READ names NOTIFY playlistsChanged)
    Q_PROPERTY(QString currentName READ currentName WRITE setCurrentName NOTIFY currentNameChanged)
    Q_PROPERTY(int revision READ revision NOTIFY playlistsChanged)

public:
    enum Roles { NameRole = Qt::UserRole + 1, TrackCountRole, CoverUrlRole };
    explicit PlaylistModel(TrackModel *library, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return m_playlists.size(); }
    QStringList names() const;
    QString currentName() const { return m_currentName; }
    int revision() const { return m_revision; }
    void setCurrentName(const QString &name);

    Q_INVOKABLE bool createPlaylist(const QString &name);
    Q_INVOKABLE bool renameCurrent(const QString &name);
    Q_INVOKABLE bool deleteCurrent();
    Q_INVOKABLE bool addTrackToCurrent(int libraryIndex);
    Q_INVOKABLE bool addTrackToPlaylist(int libraryIndex, const QString &playlistName);
    Q_INVOKABLE void removeTrackAt(int playlistIndex);
    Q_INVOKABLE QVariantList currentTracks() const;
    Q_INVOKABLE QString currentTrackUrlAt(int playlistIndex) const;

signals:
    void playlistsChanged();
    void currentNameChanged();

private:
    int indexOfName(const QString &name) const;
    void load();
    void save() const;
    void notifyChanged();

    TrackModel *m_library{nullptr};
    QVector<PlaylistEntry> m_playlists;
    QString m_currentName;
    int m_revision{0};
};
