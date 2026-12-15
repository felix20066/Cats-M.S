#include "PlaylistModel.h"

#include <QSettings>
#include <QVariantMap>

PlaylistModel::PlaylistModel(TrackModel *library, QObject *parent)
    : QAbstractListModel(parent), m_library(library)
{
    load();
    if (m_library) {
        connect(m_library, &QAbstractItemModel::modelReset, this, [this]() {
            if (!m_playlists.isEmpty())
                emit dataChanged(index(0), index(m_playlists.size() - 1), {CoverUrlRole});
            notifyChanged();
        });
        connect(m_library, &QAbstractItemModel::rowsInserted, this, [this]() {
            if (!m_playlists.isEmpty())
                emit dataChanged(index(0), index(m_playlists.size() - 1), {CoverUrlRole});
            notifyChanged();
        });
    }
}

int PlaylistModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_playlists.size();
}

QVariant PlaylistModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_playlists.size()) return {};
    const PlaylistEntry &playlist = m_playlists.at(index.row());
    if (role == NameRole) return playlist.name;
    if (role == TrackCountRole) return playlist.urls.size();
    if (role == CoverUrlRole && m_library) {
        for (const QString &url : playlist.urls) {
            const int libraryIndex = m_library->indexOfUrl(url);
            const Track *track = m_library->trackAt(libraryIndex);
            if (track && !track->coverUrl.isEmpty()) return track->coverUrl.toString();
        }
        return QString();
    }
    return {};
}

QHash<int, QByteArray> PlaylistModel::roleNames() const
{
    return {
        {NameRole, QByteArrayLiteral("name")},
        {TrackCountRole, QByteArrayLiteral("trackCount")},
        {CoverUrlRole, QByteArrayLiteral("coverUrl")}
    };
}

QStringList PlaylistModel::names() const
{
    QStringList result;
    for (const PlaylistEntry &playlist : m_playlists) result.push_back(playlist.name);
    return result;
}

void PlaylistModel::setCurrentName(const QString &name)
{
    if (name == m_currentName || indexOfName(name) < 0) return;
    m_currentName = name;
    emit currentNameChanged();
    notifyChanged();
    save();
}

bool PlaylistModel::createPlaylist(const QString &rawName)
{
    const QString name = rawName.trimmed();
    if (name.isEmpty() || indexOfName(name) >= 0) return false;
    beginInsertRows(QModelIndex(), m_playlists.size(), m_playlists.size());
    m_playlists.push_back({name, {}});
    endInsertRows();
    m_currentName = name;
    emit currentNameChanged();
    notifyChanged();
    save();
    return true;
}

bool PlaylistModel::renameCurrent(const QString &rawName)
{
    const QString name = rawName.trimmed();
    const int index = indexOfName(m_currentName);
    if (index < 0 || name.isEmpty() || (name != m_currentName && indexOfName(name) >= 0)) return false;
    if (name == m_currentName) return true;
    m_playlists[index].name = name;
    m_currentName = name;
    emit dataChanged(this->index(index), this->index(index), {NameRole});
    emit currentNameChanged();
    notifyChanged();
    save();
    return true;
}

bool PlaylistModel::deleteCurrent()
{
    const int index = indexOfName(m_currentName);
    if (index < 0 || m_playlists.size() <= 1) return false;
    beginRemoveRows(QModelIndex(), index, index);
    m_playlists.removeAt(index);
    endRemoveRows();
    m_currentName = m_playlists.first().name;
    emit currentNameChanged();
    notifyChanged();
    save();
    return true;
}

bool PlaylistModel::addTrackToCurrent(int libraryIndex)
{
    return addTrackToPlaylist(libraryIndex, m_currentName);
}

bool PlaylistModel::addTrackToPlaylist(int libraryIndex, const QString &playlistName)
{
    if (!m_library) return false;
    const Track *track = m_library->trackAt(libraryIndex);
    const int playlistIndex = indexOfName(playlistName);
    if (!track || playlistIndex < 0) return false;
    const QString url = track->url.toString();
    if (m_playlists[playlistIndex].urls.contains(url)) return false;
    m_playlists[playlistIndex].urls.push_back(url);
    emit dataChanged(index(playlistIndex), index(playlistIndex), {TrackCountRole, CoverUrlRole});
    notifyChanged();
    save();
    return true;
}

void PlaylistModel::removeTrackAt(int playlistIndex)
{
    const int index = indexOfName(m_currentName);
    if (index < 0 || playlistIndex < 0 || playlistIndex >= m_playlists[index].urls.size()) return;
    m_playlists[index].urls.removeAt(playlistIndex);
    emit dataChanged(this->index(index), this->index(index), {TrackCountRole, CoverUrlRole});
    notifyChanged();
    save();
}

QVariantList PlaylistModel::currentTracks() const
{
    QVariantList result;
    const int index = indexOfName(m_currentName);
    if (index < 0) return result;
    for (const QString &url : m_playlists.at(index).urls) {
        QVariantMap item;
        item.insert(QStringLiteral("url"), url);
        item.insert(QStringLiteral("coverUrl"), QString());
        const int libraryIndex = m_library ? m_library->indexOfUrl(url) : -1;
        item.insert(QStringLiteral("libraryIndex"), libraryIndex);
        if (libraryIndex >= 0 && m_library) {
            const Track *track = m_library->trackAt(libraryIndex);
            if (track) {
                item.insert(QStringLiteral("title"), track->title);
                item.insert(QStringLiteral("artist"), track->artist);
                item.insert(QStringLiteral("album"), track->album);
                item.insert(QStringLiteral("coverUrl"), track->coverUrl.toString());
            }
        } else {
            const QUrl parsed(url);
            item.insert(QStringLiteral("title"), parsed.fileName());
            item.insert(QStringLiteral("artist"), QStringLiteral("Archivo no disponible"));
            item.insert(QStringLiteral("album"), QString());
        }
        result.push_back(item);
    }
    return result;
}

QString PlaylistModel::currentTrackUrlAt(int playlistIndex) const
{
    const int index = indexOfName(m_currentName);
    if (index < 0 || playlistIndex < 0 || playlistIndex >= m_playlists[index].urls.size()) return {};
    return m_playlists[index].urls.at(playlistIndex);
}

int PlaylistModel::indexOfName(const QString &name) const
{
    for (int i = 0; i < m_playlists.size(); ++i)
        if (m_playlists.at(i).name == name) return i;
    return -1;
}

void PlaylistModel::load()
{
    QSettings settings;
    const QVariantMap stored = settings.value(QStringLiteral("playlists/data")).toMap();
    for (auto it = stored.cbegin(); it != stored.cend(); ++it)
        m_playlists.push_back({it.key(), it.value().toStringList()});

    if (m_playlists.isEmpty()) m_playlists.push_back({QStringLiteral("Favoritas"), {}});
    const QString wanted = settings.value(QStringLiteral("playlists/current"), m_playlists.first().name).toString();
    m_currentName = indexOfName(wanted) >= 0 ? wanted : m_playlists.first().name;
    save();
}

void PlaylistModel::save() const
{
    QVariantMap stored;
    for (const PlaylistEntry &playlist : m_playlists) stored.insert(playlist.name, playlist.urls);
    QSettings settings;
    settings.setValue(QStringLiteral("playlists/data"), stored);
    settings.setValue(QStringLiteral("playlists/current"), m_currentName);
    settings.sync();
}

void PlaylistModel::notifyChanged()
{
    ++m_revision;
    emit playlistsChanged();
}
