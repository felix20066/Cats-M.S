#pragma once

#include <QAbstractListModel>
#include <QUrl>
#include <QVector>
#include <QStringList>
#include <QHash>
#include <QThreadPool>

class QTimer;

struct Track {
    QString title;
    QString artist;
    QString album;
    QUrl url;
    QUrl coverUrl;
    qint64 durationMs{0};
};

class TrackModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles {
        TitleRole = Qt::UserRole + 1,
        ArtistRole,
        AlbumRole,
        UrlRole,
        CoverUrlRole,
        DurationRole
    };

    explicit TrackModel(QObject *parent = nullptr);
    ~TrackModel() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    int count() const { return m_tracks.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE int addFiles(const QList<QUrl> &urls);
    Q_INVOKABLE int addFolder(const QUrl &folderUrl);
    Q_INVOKABLE void removeAt(int row);
    Q_INVOKABLE QString urlAt(int row) const;
    QString pathAt(int row) const;
    Q_INVOKABLE int indexOfUrl(const QString &url) const;
    int indexOfPath(const QString &canonicalPath) const;
    Q_INVOKABLE void sortBy(const QString &field, bool ascending = true);
    const Track *trackAt(int row) const;

signals:
    void trackAdded(int row);
    void countChanged();

private:
    int addLocalFiles(const QStringList &paths, bool persistAfter = true, bool inspectMetadata = true);
    void loadSavedLibrary();
    void saveLibrary() const;
    void rebuildPathIndex();
    void scheduleLibrarySave();
    Track readTrack(const QString &path) const;
    void scheduleMetadataDiscovery(const QString &path);
    void applyDiscoveredMetadata(const QString &path, const QString &title,
                                 const QString &artist, const QString &album,
                                 qint64 durationMs, const QString &coverPath);

    QVector<Track> m_tracks;
    QStringList m_paths;
    QHash<QString, int> m_pathToIndex;
    QThreadPool m_metadataPool;
    QTimer *m_sortSaveTimer{nullptr};
};
