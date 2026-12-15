#include "TrackModel.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QBuffer>
#include <QMetaObject>
#include <QPointer>
#include <QSaveFile>
#include <QThread>
#include <QThreadPool>
#include <QRunnable>
#include <QSettings>
#include <QStandardPaths>
#include <QSet>
#include <QTimer>
#include <QUrl>

#include <algorithm>

#ifdef CATS_HAS_GST_DISCOVERER
#include <gst/pbutils/pbutils.h>
#include <gst/tag/tag.h>
#endif

namespace {
const QStringList supportedExtensions{
    QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("ogg"),
    QStringLiteral("opus"), QStringLiteral("m4a"), QStringLiteral("wav"),
    QStringLiteral("aac"), QStringLiteral("oga"), QStringLiteral("aiff"),
    QStringLiteral("wma")
};

bool isSupportedAudio(const QString &path)
{
    return supportedExtensions.contains(QFileInfo(path).suffix().toLower());
}

#ifdef CATS_HAS_GST_DISCOVERER
QString readTagString(const GstTagList *tags, const char *tag, const QString &fallback)
{
    if (!tags) return fallback;
    gchar *value = nullptr;
    if (!gst_tag_list_get_string(tags, tag, &value) || !value) return fallback;
    const QString result = QString::fromUtf8(value).trimmed();
    g_free(value);
    return result.isEmpty() ? fallback : result;
}

QString saveEmbeddedCover(const QString &path, const GstTagList *tags)
{
    if (!tags) return {};

    GstSample *sample = nullptr;
    if (!gst_tag_list_get_sample(tags, GST_TAG_IMAGE, &sample) || !sample) {
        if (!gst_tag_list_get_sample(tags, GST_TAG_PREVIEW_IMAGE, &sample) || !sample)
            return {};
    }

    QString savedPath;
    GstBuffer *buffer = gst_sample_get_buffer(sample);
    GstMapInfo map{};
    if (buffer && gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        constexpr gsize maxEncodedBytes = 8 * 1024 * 1024;
        if (map.size > 0 && map.size <= maxEncodedBytes) {
            QByteArray encoded(reinterpret_cast<const char *>(map.data),
                               static_cast<qsizetype>(map.size));
            QBuffer imageBuffer(&encoded);
            if (imageBuffer.open(QIODevice::ReadOnly)) {
                QImageReader reader(&imageBuffer);
                reader.setAutoTransform(true);
                QSize dimensions = reader.size();
                const qint64 pixelCount = static_cast<qint64>(dimensions.width())
                    * static_cast<qint64>(dimensions.height());
                if (dimensions.isValid() && dimensions.width() > 0
                    && dimensions.height() > 0 && dimensions.width() <= 10000
                    && dimensions.height() <= 10000 && pixelCount <= 40000000) {
                    dimensions.scale(512, 512, Qt::KeepAspectRatio);
                    reader.setScaledSize(dimensions);
                    QImage image = reader.read();
                    if (!image.isNull()) {
                        const QString cacheRoot = QStandardPaths::writableLocation(
                            QStandardPaths::CacheLocation);
                        const QString coverDir = QDir(cacheRoot).filePath(
                            QStringLiteral("covers"));
                        if (!cacheRoot.isEmpty() && QDir().mkpath(coverDir)) {
                            const QByteArray hash = QCryptographicHash::hash(
                                path.toUtf8(), QCryptographicHash::Sha1).toHex();
                            const QString target = QDir(coverDir).filePath(
                                QString::fromLatin1(hash) + QStringLiteral(".jpg"));
                            QSaveFile output(target);
                            if (output.open(QIODevice::WriteOnly)) {
                                QByteArray jpeg;
                                QBuffer jpegBuffer(&jpeg);
                                const QImage thumbnail = image.convertToFormat(QImage::Format_RGB32);
                                if (jpegBuffer.open(QIODevice::WriteOnly)
                                    && thumbnail.save(&jpegBuffer, "JPG", 84)
                                    && output.write(jpeg) == jpeg.size()
                                    && output.commit()) {
                                    savedPath = target;
                                } else {
                                    output.cancelWriting();
                                }
                            }
                        }
                    }
                }
            }
        }
        gst_buffer_unmap(buffer, &map);
    }
    gst_sample_unref(sample);
    return savedPath;
}
#endif
}

TrackModel::TrackModel(QObject *parent) : QAbstractListModel(parent)
{
    m_sortSaveTimer = new QTimer(this);
    m_sortSaveTimer->setSingleShot(true);
    m_sortSaveTimer->setInterval(700);
    connect(m_sortSaveTimer, &QTimer::timeout, this, [this]() { saveLibrary(); });

    // Metadata inspection runs off the UI thread. Keep a single low-priority
    // worker so importing a folder cannot saturate all CPU cores.
    m_metadataPool.setMaxThreadCount(1);
    m_metadataPool.setThreadPriority(QThread::LowPriority);
    m_metadataPool.setExpiryTimeout(10000);
    loadSavedLibrary();
}

TrackModel::~TrackModel()
{
    if (m_sortSaveTimer && m_sortSaveTimer->isActive()) {
        m_sortSaveTimer->stop();
        saveLibrary();
    }
    m_metadataPool.clear();
    m_metadataPool.waitForDone(1500);
}

int TrackModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_tracks.size();
}

QVariant TrackModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tracks.size()) return {};
    const Track &track = m_tracks.at(index.row());
    switch (role) {
    case TitleRole: return track.title;
    case ArtistRole: return track.artist;
    case AlbumRole: return track.album;
    case UrlRole: return track.url.toString();
    case CoverUrlRole: return track.coverUrl.toString();
    case DurationRole: return track.durationMs;
    default: return {};
    }
}

QHash<int, QByteArray> TrackModel::roleNames() const
{
    return {
        {TitleRole, QByteArrayLiteral("title")},
        {ArtistRole, QByteArrayLiteral("artist")},
        {AlbumRole, QByteArrayLiteral("album")},
        {UrlRole, QByteArrayLiteral("url")},
        {CoverUrlRole, QByteArrayLiteral("coverUrl")},
        {DurationRole, QByteArrayLiteral("durationMs")}
    };
}

int TrackModel::addFiles(const QList<QUrl> &urls)
{
    QStringList paths;
    paths.reserve(urls.size());
    for (const QUrl &url : urls) {
        if (url.isLocalFile()) paths.push_back(url.toLocalFile());
    }
    return addLocalFiles(paths);
}

int TrackModel::addFolder(const QUrl &folderUrl)
{
    if (!folderUrl.isLocalFile()) return 0;
    const QString folder = folderUrl.toLocalFile();
    if (!QFileInfo(folder).isDir()) return 0;

    QStringList paths;
    QDirIterator iterator(folder, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
    while (iterator.hasNext()) {
        const QString path = iterator.next();
        if (isSupportedAudio(path)) paths.push_back(path);
    }
    return addLocalFiles(paths);
}

int TrackModel::addLocalFiles(const QStringList &paths, bool persistAfter, bool inspectMetadata)
{
    QStringList accepted;
    QSet<QString> seen;
    for (const QString &existingPath : m_paths) seen.insert(existingPath);

    for (const QString &path : paths) {
        const QFileInfo info(path);
        if (!info.exists() || !info.isFile() || !isSupportedAudio(path)) continue;
        const QString canonicalPath = info.canonicalFilePath().isEmpty()
            ? info.absoluteFilePath() : info.canonicalFilePath();
        if (seen.contains(canonicalPath)) continue;
        seen.insert(canonicalPath);
        accepted.push_back(canonicalPath);
    }

    if (accepted.isEmpty()) return 0;

    const int firstRow = m_tracks.size();
    const int lastRow = firstRow + accepted.size() - 1;
    beginInsertRows(QModelIndex(), firstRow, lastRow);
    for (const QString &path : accepted) {
        const int row = m_tracks.size();
        m_tracks.push_back(readTrack(path));
        m_paths.push_back(path);
        m_pathToIndex.insert(path, row);
    }
    endInsertRows();

    for (int row = firstRow; row <= lastRow; ++row) emit trackAdded(row);
    emit countChanged();
    if (persistAfter) saveLibrary();

    // The tracks are already visible and playable. Tag/cover probing is
    // optional background work and never blocks model insertion or QML.
    if (inspectMetadata) {
        for (const QString &path : accepted)
            scheduleMetadataDiscovery(path);
    }
    return accepted.size();
}

Track TrackModel::readTrack(const QString &path) const
{
    const QFileInfo info(path);
    Track track;
    track.title = info.completeBaseName();
    track.artist = QStringLiteral("Artista desconocido");
    track.album = QStringLiteral("Álbum desconocido");
    track.url = QUrl::fromLocalFile(path);

    // Only check a few conventional sidecar covers. Embedded images are
    // processed by the background metadata worker at a bounded resolution.
    const QStringList localCovers{
        info.dir().filePath(QStringLiteral("cover.jpg")),
        info.dir().filePath(QStringLiteral("cover.png")),
        info.dir().filePath(QStringLiteral("folder.jpg")),
        info.dir().filePath(QStringLiteral("folder.png")),
        info.dir().filePath(QStringLiteral("front.jpg")),
        info.dir().filePath(QStringLiteral("albumart.jpg"))
    };
    for (const QString &coverPath : localCovers) {
        if (QFileInfo::exists(coverPath)) {
            track.coverUrl = QUrl::fromLocalFile(coverPath);
            break;
        }
    }
    return track;
}

void TrackModel::scheduleMetadataDiscovery(const QString &path)
{
#ifdef CATS_HAS_GST_DISCOVERER
    QPointer<TrackModel> guard(this);
    auto *task = QRunnable::create([guard, path]() {
        if (!guard) return;

        int argc = 0;
        char **argv = nullptr;
        gst_init(&argc, &argv);

        GError *createError = nullptr;
        GstDiscoverer *discoverer = gst_discoverer_new(2 * GST_SECOND, &createError);
        if (createError) g_error_free(createError);
        if (!discoverer) return;

        const QUrl fileUrl = QUrl::fromLocalFile(path);
        const QByteArray uri = fileUrl.toString(QUrl::FullyEncoded).toUtf8();
        GError *discoverError = nullptr;
        GstDiscovererInfo *infoResult = gst_discoverer_discover_uri(
            discoverer, uri.constData(), &discoverError);

        QString title;
        QString artist;
        QString album;
        qint64 durationMs = 0;
        QString embeddedCoverPath;

        if (infoResult) {
            const GstClockTime duration = gst_discoverer_info_get_duration(infoResult);
            if (GST_CLOCK_TIME_IS_VALID(duration))
                durationMs = static_cast<qint64>(duration / GST_MSECOND);

            // Tags can live on the container OR on an individual audio stream.
            // Check both so embedded ID3/FLAC/MP4 artwork is not missed.
            auto consumeTags = [&](const GstTagList *tags) {
                if (!tags) return;
                if (title.isEmpty()) title = readTagString(tags, GST_TAG_TITLE, QString());
                if (artist.isEmpty()) artist = readTagString(tags, GST_TAG_ARTIST, QString());
                if (album.isEmpty()) album = readTagString(tags, GST_TAG_ALBUM, QString());
                if (embeddedCoverPath.isEmpty())
                    embeddedCoverPath = saveEmbeddedCover(path, tags);
            };

            consumeTags(gst_discoverer_info_get_tags(infoResult));

            GList *streams = gst_discoverer_info_get_stream_list(infoResult);
            for (GList *node = streams; node && embeddedCoverPath.isEmpty(); node = node->next) {
                auto *streamInfo = GST_DISCOVERER_STREAM_INFO(node->data);
                if (!streamInfo) continue;

                consumeTags(gst_discoverer_stream_info_get_tags(streamInfo));
                if (embeddedCoverPath.isEmpty()
                    && GST_IS_DISCOVERER_CONTAINER_INFO(streamInfo)) {
                    const auto *containerInfo = GST_DISCOVERER_CONTAINER_INFO(streamInfo);
                    consumeTags(gst_discoverer_container_info_get_tags(containerInfo));
                }
            }
            if (streams) gst_discoverer_stream_info_list_free(streams);
            gst_discoverer_info_unref(infoResult);
        }
        if (discoverError) g_error_free(discoverError);
        g_object_unref(discoverer);

        // Even when a file has no embedded tags/artwork, report completion so
        // the library can remember that it was inspected and avoid rescanning
        // the same file on every application launch.
        if (!guard) return;

        QMetaObject::invokeMethod(guard.data(),
            [guard, path, title, artist, album, durationMs, embeddedCoverPath]() {
                if (!guard) return;
                guard->applyDiscoveredMetadata(path, title, artist, album,
                                               durationMs, embeddedCoverPath);
            }, Qt::QueuedConnection);
    });
    m_metadataPool.start(task);
#else
    Q_UNUSED(path);
#endif
}

void TrackModel::applyDiscoveredMetadata(const QString &path,
                                         const QString &title,
                                         const QString &artist,
                                         const QString &album,
                                         qint64 durationMs,
                                         const QString &coverPath)
{
    const int row = indexOfPath(path);
    if (row < 0) return;

    Track &track = m_tracks[row];
    QVector<int> changedRoles;
    if (!title.isEmpty() && track.title != title) {
        track.title = title;
        changedRoles.push_back(TitleRole);
    }
    if (!artist.isEmpty() && track.artist != artist) {
        track.artist = artist;
        changedRoles.push_back(ArtistRole);
    }
    if (!album.isEmpty() && track.album != album) {
        track.album = album;
        changedRoles.push_back(AlbumRole);
    }
    if (durationMs > 0 && track.durationMs != durationMs) {
        track.durationMs = durationMs;
        changedRoles.push_back(DurationRole);
    }
    if (!coverPath.isEmpty()) {
        const QUrl coverUrl = QUrl::fromLocalFile(coverPath);
        if (track.coverUrl != coverUrl) {
            track.coverUrl = coverUrl;
            changedRoles.push_back(CoverUrlRole);
        }
    }

    // Persist a scan marker even when a file has no embedded artwork. This
    // allows old libraries to be scanned once after upgrading without starting
    // the same metadata job on every subsequent launch.
    QSettings settings;
    const QByteArray hash = QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex();
    QVariantMap metadata;
    metadata.insert(QStringLiteral("title"), track.title);
    metadata.insert(QStringLiteral("artist"), track.artist);
    metadata.insert(QStringLiteral("album"), track.album);
    metadata.insert(QStringLiteral("durationMs"), track.durationMs);
    metadata.insert(QStringLiteral("coverPath"), track.coverUrl.toLocalFile());
    metadata.insert(QStringLiteral("inspected"), true);
    settings.setValue(QStringLiteral("library/metadata/") + QString::fromLatin1(hash), metadata);

    if (!changedRoles.isEmpty())
        emit dataChanged(index(row, 0), index(row, 0), changedRoles);
}

void TrackModel::removeAt(int row)
{
    if (row < 0 || row >= m_tracks.size()) return;
    beginRemoveRows(QModelIndex(), row, row);
    const QString removedPath = m_paths.at(row);
    m_tracks.removeAt(row);
    m_paths.removeAt(row);
    const QByteArray removedHash = QCryptographicHash::hash(removedPath.toUtf8(), QCryptographicHash::Sha1).toHex();
    QSettings settings;
    settings.remove(QStringLiteral("library/metadata/") + QString::fromLatin1(removedHash));
    rebuildPathIndex();
    endRemoveRows();
    saveLibrary();
    emit countChanged();
}

QString TrackModel::urlAt(int row) const
{
    if (row < 0 || row >= m_tracks.size()) return {};
    return m_tracks.at(row).url.toString();
}

QString TrackModel::pathAt(int row) const
{
    if (row < 0 || row >= m_paths.size()) return {};
    return m_paths.at(row);
}

int TrackModel::indexOfUrl(const QString &url) const
{
    const QUrl input(url);
    const QString path = input.isLocalFile() ? input.toLocalFile() : url;
    if (path.isEmpty()) return -1;
    const QFileInfo info(path);
    QString normalized = info.canonicalFilePath();
    if (normalized.isEmpty()) normalized = info.absoluteFilePath();
    return indexOfPath(normalized);
}

int TrackModel::indexOfPath(const QString &canonicalPath) const
{
    if (canonicalPath.isEmpty()) return -1;
    return m_pathToIndex.value(canonicalPath, -1);
}

void TrackModel::rebuildPathIndex()
{
    m_pathToIndex.clear();
    m_pathToIndex.reserve(m_paths.size());
    for (int row = 0; row < m_paths.size(); ++row)
        m_pathToIndex.insert(m_paths.at(row), row);
}

void TrackModel::sortBy(const QString &field, bool ascending)
{
    const int trackCount = m_tracks.size();
    if (trackCount < 2) return;

    const QString key = field.toLower();
    const bool sortByDate = key == QStringLiteral("date");

    // Sort lightweight row indexes instead of copying every Track/QUrl into a
    // temporary structure. Expensive sort keys are computed exactly once.
    QVector<int> order;
    order.reserve(trackCount);
    QVector<QString> textKeys;
    QVector<qint64> dateKeys;
    if (sortByDate) dateKeys.resize(trackCount);
    else textKeys.resize(trackCount);

    for (int i = 0; i < trackCount; ++i) {
        order.push_back(i);
        const Track &track = m_tracks.at(i);
        if (sortByDate) {
            dateKeys[i] = QFileInfo(m_paths.at(i)).lastModified().toMSecsSinceEpoch();
        } else {
            const QString &value = key == QStringLiteral("artist") ? track.artist
                : key == QStringLiteral("album") ? track.album : track.title;
            textKeys[i] = value.toCaseFolded();
        }
    }

    std::sort(order.begin(), order.end(), [&](int left, int right) {
        int comparison = 0;
        if (sortByDate) {
            if (dateKeys[left] < dateKeys[right]) comparison = -1;
            else if (dateKeys[left] > dateKeys[right]) comparison = 1;
        } else {
            comparison = QString::compare(textKeys[left], textKeys[right], Qt::CaseSensitive);
        }

        // Preserve the previous stable-sort behavior for equal keys.
        if (comparison == 0) return left < right;
        return ascending ? comparison < 0 : comparison > 0;
    });

    QVector<Track> sortedTracks;
    QStringList sortedPaths;
    sortedTracks.reserve(trackCount);
    sortedPaths.reserve(trackCount);

    beginResetModel();
    for (const int oldRow : order) {
        sortedTracks.push_back(std::move(m_tracks[oldRow]));
        sortedPaths.push_back(std::move(m_paths[oldRow]));
    }
    m_tracks = std::move(sortedTracks);
    m_paths = std::move(sortedPaths);
    rebuildPathIndex();
    endResetModel();

    // Changing sort repeatedly should not synchronously rewrite the whole
    // library settings file on every click. Persist once the user pauses.
    scheduleLibrarySave();
}

void TrackModel::scheduleLibrarySave()
{
    if (m_sortSaveTimer) m_sortSaveTimer->start();
}

const Track *TrackModel::trackAt(int row) const
{
    if (row < 0 || row >= m_tracks.size()) return nullptr;
    return &m_tracks.at(row);
}

void TrackModel::loadSavedLibrary()
{
    QSettings settings;
    const QStringList saved = settings.value(QStringLiteral("library/paths")).toStringList();
    addLocalFiles(saved, false, false);

    for (int row = 0; row < m_paths.size(); ++row) {
        const QByteArray hash = QCryptographicHash::hash(m_paths.at(row).toUtf8(),
                                                         QCryptographicHash::Sha1).toHex();
        const QVariantMap metadata = settings.value(
            QStringLiteral("library/metadata/") + QString::fromLatin1(hash)).toMap();
        Track &track = m_tracks[row];
        const QString title = metadata.value(QStringLiteral("title")).toString();
        const QString artist = metadata.value(QStringLiteral("artist")).toString();
        const QString album = metadata.value(QStringLiteral("album")).toString();
        const QString coverPath = metadata.value(QStringLiteral("coverPath")).toString();
        if (!title.isEmpty()) track.title = title;
        if (!artist.isEmpty()) track.artist = artist;
        if (!album.isEmpty()) track.album = album;
        track.durationMs = metadata.value(QStringLiteral("durationMs")).toLongLong();
        if (!coverPath.isEmpty() && QFileInfo::exists(coverPath))
            track.coverUrl = QUrl::fromLocalFile(coverPath);

        // Older versions did not mark files as inspected. Re-read their tags
        // once in the low-priority worker so album art appears after upgrading.
        if (track.coverUrl.isEmpty()
            && !metadata.value(QStringLiteral("inspected"), false).toBool()) {
            scheduleMetadataDiscovery(m_paths.at(row));
        }
    }

    if (m_paths.size() != saved.size()) saveLibrary();
}

void TrackModel::saveLibrary() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("library/paths"), m_paths);
    settings.sync();
}
