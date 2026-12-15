#include "PlayerController.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QTextStream>
#include <QUrl>
#include <QRandomGenerator>
#include <QSet>
#include <algorithm>
#include <iterator>
#include <utility>

PlayerController::PlayerController(TrackModel *model, QObject *parent)
    : QObject(parent), m_model(model)
{
    int argc = 0;
    char **argv = nullptr;
    gst_init(&argc, &argv);

    m_pipeline = gst_element_factory_make("playbin", "cats-player");
    if (!m_pipeline) {
        QTimer::singleShot(0, this, [this]() {
            emit playbackError(QStringLiteral("No se pudo crear el motor GStreamer. Revisa la instalación de GStreamer."));
        });
    } else {
        g_object_set(m_pipeline, "volume", m_volume, nullptr);
        m_bus = gst_element_get_bus(m_pipeline);
    }

    if (m_model) {
        // Older versions persisted file URLs; pathForIndex() normalizes them
        // into canonical paths while keeping existing users' queues intact.
        const QSettings settings;
        const QStringList savedQueue = settings.value(QStringLiteral("player/queue")).toStringList();
        m_queueManual = settings.value(QStringLiteral("player/queueManual"), !savedQueue.isEmpty()).toBool();
        QSet<QString> restoredPaths;
        restoredPaths.reserve(QueueLimit);
        for (const QString &savedEntry : savedQueue) {
            if (m_queue.size() >= QueueLimit) break;
            const int index = m_model->indexOfUrl(savedEntry);
            if (index < 0) continue;
            const QString path = pathForIndex(index);
            if (!path.isEmpty() && !restoredPaths.contains(path)) {
                restoredPaths.insert(path);
                m_queue.push_back(path);
            }
        }
        connect(m_model, &QAbstractItemModel::modelReset, this, [this]() {
            // Sorting changes library row numbers but queue entries are stored
            // by canonical path. Only notify QML if pruning actually changed it.
            m_currentIndex = indexForPath(m_currentTrackPath);
            const bool queueWasPruned = pruneQueue();
            emit currentTrackChanged();
            // Queue rows are keyed by canonical paths; sorting does not change
            // their presentation. Avoid rebuilding the queue model on every sort.
            if (queueWasPruned) notifyQueueChanged();
        });
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, [this]() {
            const int updatedIndex = indexForPath(m_currentTrackPath);
            if (!m_currentTrackPath.isEmpty() && updatedIndex < 0) {
                if (m_pipeline) gst_element_set_state(m_pipeline, GST_STATE_NULL);
                m_currentTrackPath.clear();
                m_currentIndex = -1;
                m_positionMs = 0;
                m_durationMs = 0;
                setPlaying(false);
                loadLyricsForCurrentTrack();
                emit positionChanged();
                emit durationChanged();
            } else {
                m_currentIndex = updatedIndex;
            }
            const bool queueWasPruned = pruneQueue();
            emit currentTrackChanged();
            if (queueWasPruned) notifyQueueChanged();
        });
    }

    m_queueSaveTimer = new QTimer(this);
    m_queueSaveTimer->setSingleShot(true);
    m_queueSaveTimer->setInterval(500);
    connect(m_queueSaveTimer, &QTimer::timeout, this, [this]() { saveQueue(); });

    m_timer = new QTimer(this);
    m_timer->setInterval(250);
    connect(m_timer, &QTimer::timeout, this, &PlayerController::pollPosition);
    m_timer->start();
}

PlayerController::~PlayerController()
{
    if (m_queueSaveTimer && m_queueSaveTimer->isActive()) {
        m_queueSaveTimer->stop();
        saveQueue();
    }
    if (m_pipeline) gst_element_set_state(m_pipeline, GST_STATE_NULL);
    if (m_bus) gst_object_unref(m_bus);
    if (m_pipeline) gst_object_unref(m_pipeline);
}

QString PlayerController::currentTitle() const
{
    const Track *track = m_model ? m_model->trackAt(m_currentIndex) : nullptr;
    return track ? track->title : QStringLiteral("Nada reproduciéndose");
}

QString PlayerController::currentArtist() const
{
    const Track *track = m_model ? m_model->trackAt(m_currentIndex) : nullptr;
    return track ? track->artist : QStringLiteral("Selecciona una canción");
}

QString PlayerController::currentAlbum() const
{
    const Track *track = m_model ? m_model->trackAt(m_currentIndex) : nullptr;
    return track ? track->album : QString();
}

QUrl PlayerController::currentCoverUrl() const
{
    const Track *track = m_model ? m_model->trackAt(m_currentIndex) : nullptr;
    return track ? track->coverUrl : QUrl();
}

void PlayerController::playAt(int index)
{
    startTrack(index, true);
}

void PlayerController::startTrack(int index, bool rebuildQueue)
{
    if (!m_pipeline || !m_model || index < 0 || index >= m_model->rowCount()) return;

    const QString localPath = pathForIndex(index);
    if (localPath.isEmpty() || !QFileInfo::exists(localPath)) {
        emit playbackError(QStringLiteral("El archivo de audio ya no existe o no se puede abrir."));
        return;
    }

    const QUrl url = QUrl::fromLocalFile(localPath);
    const QByteArray uri = url.toString(QUrl::FullyEncoded).toUtf8();
    gst_element_set_state(m_pipeline, GST_STATE_NULL);
    g_object_set(m_pipeline, "uri", uri.constData(), nullptr);
    m_currentIndex = index;
    m_currentTrackPath = QFileInfo(localPath).canonicalFilePath();
    if (m_currentTrackPath.isEmpty()) m_currentTrackPath = QFileInfo(localPath).absoluteFilePath();

    m_queue.removeAll(m_currentTrackPath);
    // Only rebuild when the user explicitly starts a library track. Advancing
    // through a manually edited queue must not unexpectedly refill/reorder it.
    if (rebuildQueue)
        populateUpcomingTracks(index);

    m_positionMs = 0;
    m_durationMs = 0;
    const GstStateChangeReturn stateResult = gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
    if (stateResult == GST_STATE_CHANGE_FAILURE) {
        setPlaying(false);
        emit playbackError(QStringLiteral("GStreamer no pudo iniciar esta canción. Comprueba los códecs y la salida de audio."));
    } else {
        setPlaying(true);
    }
    loadLyricsForCurrentTrack();
    emit currentTrackChanged();
    emit positionChanged();
    emit durationChanged();
    notifyQueueChanged();
}

void PlayerController::populateUpcomingTracks(int currentIndex)
{
    m_queue.clear();
    m_queueManual = false;
    if (!m_model) return;

    const int count = m_model->rowCount();
    if (count < 2 || currentIndex < 0 || currentIndex >= count) return;
    const int targetCount = qMin(QueueLimit, count - 1);
    m_queue.reserve(targetCount);

    if (!m_shuffle) {
        const int endIndex = qMin(count, currentIndex + 1 + targetCount);
        for (int i = currentIndex + 1; i < endIndex; ++i) {
            const QString path = pathForIndex(i);
            if (!path.isEmpty()) m_queue.push_back(path);
        }
        return;
    }

    // Draw only the 35 required upcoming tracks instead of building and
    // shuffling a second list as large as the whole library.
    QSet<int> selectedRows;
    selectedRows.reserve(targetCount);
    while (selectedRows.size() < targetCount) {
        int row = QRandomGenerator::global()->bounded(count - 1);
        if (row >= currentIndex) ++row; // map [0, count-2] around current row
        if (selectedRows.contains(row)) continue;
        selectedRows.insert(row);
        const QString path = pathForIndex(row);
        if (!path.isEmpty()) m_queue.push_back(path);
    }
}
void PlayerController::togglePlayback()
{
    if (!m_pipeline) return;
    if (m_playing) {
        gst_element_set_state(m_pipeline, GST_STATE_PAUSED);
        setPlaying(false);
    } else if (m_currentIndex >= 0) {
        gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
        setPlaying(true);
    } else if (m_model && m_model->rowCount() > 0) {
        playAt(0);
    }
}

void PlayerController::next()
{
    if (!m_model || m_model->rowCount() <= 0) return;

    if (m_repeat && m_currentIndex >= 0) {
        playAt(m_currentIndex);
        return;
    }

    bool removedUnavailableEntry = false;
    while (!m_queue.isEmpty()) {
        const QString nextPath = m_queue.takeFirst();
        const int nextIndex = indexForPath(nextPath);
        if (nextIndex >= 0) {
            startTrack(nextIndex, false);
            return;
        }
        removedUnavailableEntry = true;
    }
    if (removedUnavailableEntry) {
        notifyQueueChanged();
    }

    int nextIndex = 0;
    if (m_shuffle && m_model->rowCount() > 1) {
        do {
            nextIndex = QRandomGenerator::global()->bounded(m_model->rowCount());
        } while (nextIndex == m_currentIndex);
    } else {
        if (m_currentIndex >= m_model->rowCount() - 1) {
            gst_element_set_state(m_pipeline, GST_STATE_PAUSED);
            gst_element_seek_simple(m_pipeline, GST_FORMAT_TIME,
                static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT), 0);
            m_positionMs = 0;
            emit positionChanged();
            setPlaying(false);
            return;
        }
        nextIndex = m_currentIndex + 1;
    }
    playAt(nextIndex);
}

void PlayerController::previous()
{
    if (m_currentIndex < 0 || !m_model || m_model->rowCount() <= 0) return;
    if (m_positionMs > 3000) {
        seek(0);
        return;
    }
    const int previousIndex = m_currentIndex <= 0 ? 0 : m_currentIndex - 1;
    playAt(previousIndex);
}

void PlayerController::seek(qint64 positionMs)
{
    if (!m_pipeline || m_currentIndex < 0) return;
    const qint64 bounded = qBound<qint64>(0, positionMs, m_durationMs > 0 ? m_durationMs : positionMs);
    const gboolean seeked = gst_element_seek_simple(
        m_pipeline, GST_FORMAT_TIME,
        static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT),
        bounded * GST_MSECOND);
    if (!seeked) return;

    // Update the UI immediately, including when the player is paused.
    if (m_positionMs != bounded) {
        m_positionMs = bounded;
        emit positionChanged();
        updateCurrentLyric(bounded);
    }
}

void PlayerController::enqueue(int index)
{
    if (!m_model || index < 0 || index >= m_model->rowCount()) return;
    const QString path = pathForIndex(index);
    if (path.isEmpty() || path == m_currentTrackPath || m_queue.contains(path)) return;
    if (m_queue.size() >= QueueLimit) return;
    m_queue.push_back(path);
    m_queueManual = true;
    notifyQueueChanged();
}

void PlayerController::enqueueNext(int index)
{
    if (!m_model || index < 0 || index >= m_model->rowCount()) return;
    const QString path = pathForIndex(index);
    if (path.isEmpty() || path == m_currentTrackPath) return;
    if (!m_queue.isEmpty() && m_queue.first() == path) return;
    const int existingPosition = m_queue.indexOf(path);
    if (existingPosition < 0 && m_queue.size() >= QueueLimit) return;
    if (existingPosition >= 0) m_queue.removeAt(existingPosition);
    m_queue.prepend(path);
    m_queueManual = true;
    notifyQueueChanged();
}

void PlayerController::removeFromQueue(int queuePosition)
{
    if (queuePosition < 0 || queuePosition >= m_queue.size()) return;
    m_queue.removeAt(queuePosition);
    m_queueManual = true;
    notifyQueueChanged();
}

void PlayerController::moveQueueItem(int fromPosition, int toPosition)
{
    if (fromPosition < 0 || fromPosition >= m_queue.size()
        || toPosition < 0 || toPosition >= m_queue.size()
        || fromPosition == toPosition) {
        return;
    }

    const QString movingTrack = m_queue.takeAt(fromPosition);
    const int insertPosition = qBound(0, toPosition, m_queue.size());
    m_queue.insert(insertPosition, movingTrack);
    m_queueManual = true;
    notifyQueueChanged();
}

void PlayerController::moveQueueItemByPath(const QString &trackPath, int toPosition)
{
    if (m_queue.size() < 2 || toPosition < 0 || toPosition >= m_queue.size()) return;
    // Queue delegates already carry canonical paths from TrackModel; avoid
    // extra filesystem metadata lookups during drag-and-drop.
    const int fromPosition = m_queue.indexOf(trackPath);
    if (fromPosition < 0 || fromPosition == toPosition) return;

    const QString movingTrack = m_queue.takeAt(fromPosition);
    m_queue.insert(qBound(0, toPosition, m_queue.size()), movingTrack);
    m_queueManual = true;
    notifyQueueChanged();
}

void PlayerController::clearQueue()
{
    if (m_queue.isEmpty()) return;
    m_queue.clear();
    m_queueManual = true;
    notifyQueueChanged();
}

void PlayerController::playQueueAt(int queuePosition)
{
    if (queuePosition < 0 || queuePosition >= m_queue.size()) return;
    const QString path = m_queue.at(queuePosition);
    const int index = indexForPath(path);
    // Playing an item from the middle makes it current; entries before it
    // are no longer upcoming, while entries after it keep their exact order.
    m_queue = m_queue.mid(queuePosition + 1);
    if (index >= 0) startTrack(index, false);
    else {
        notifyQueueChanged();
    }
}

QVariantList PlayerController::queueItems() const
{
    if (!m_queueItemsDirty) return m_queueItemsCache;

    m_queueItemsCache.clear();
    if (!m_model) {
        m_queueItemsDirty = false;
        return m_queueItemsCache;
    }

    m_queueItemsCache.reserve(m_queue.size());
    for (const QString &path : m_queue) {
        const int libraryIndex = indexForPath(path);
        const Track *track = m_model->trackAt(libraryIndex);
        if (!track) continue;
        QVariantMap item;
        item.insert(QStringLiteral("trackPath"), path);
        item.insert(QStringLiteral("title"), track->title);
        item.insert(QStringLiteral("artist"), track->artist);
        item.insert(QStringLiteral("album"), track->album);
        item.insert(QStringLiteral("coverUrl"), track->coverUrl.toString());
        m_queueItemsCache.push_back(item);
    }
    m_queueItemsDirty = false;
    return m_queueItemsCache;
}

void PlayerController::setVolume(double value)
{
    const double bounded = qBound(0.0, value, 1.0);
    if (qFuzzyCompare(m_volume, bounded)) return;
    m_volume = bounded;
    if (m_pipeline) g_object_set(m_pipeline, "volume", m_volume, nullptr);
    emit volumeChanged();
}

void PlayerController::setShuffle(bool value)
{
    if (m_shuffle == value) return;
    m_shuffle = value;
    if (m_currentIndex >= 0 && m_model && !m_queueManual) {
        // Only generate a shuffled upcoming list when no user-managed queue exists.
        populateUpcomingTracks(m_currentIndex);
        notifyQueueChanged();
    }
    // A populated queue is user-visible state: changing shuffle must not
    // silently shuffle entries that the user has deliberately arranged.
    emit shuffleChanged();
}

void PlayerController::setRepeat(bool value)
{
    if (m_repeat == value) return;
    m_repeat = value;
    emit repeatChanged();
}

void PlayerController::setPlaying(bool value)
{
    if (m_playing == value) return;
    m_playing = value;
    emit playingChanged();
}

void PlayerController::pollPosition()
{
    if (!m_pipeline) return;
    if (m_bus) {
        while (GstMessage *message = gst_bus_pop(m_bus)) {
            handleBusMessage(message);
            gst_message_unref(message);
        }
    }
    // The bus must keep being drained while paused so errors and state changes
    // are not left pending. Position queries, however, are useful only during playback.
    if (m_currentIndex < 0 || !m_playing) return;

    gint64 position = 0;
    if (gst_element_query_position(m_pipeline, GST_FORMAT_TIME, &position)) {
        const qint64 ms = static_cast<qint64>(position / GST_MSECOND);
        if (ms != m_positionMs) {
            m_positionMs = ms;
            emit positionChanged();
            updateCurrentLyric(ms);
        }
    }

    // Local audio duration is stable; retry until GStreamer reports it once.
    if (m_durationMs <= 0) {
        gint64 duration = 0;
        if (gst_element_query_duration(m_pipeline, GST_FORMAT_TIME, &duration)) {
            const qint64 ms = static_cast<qint64>(duration / GST_MSECOND);
            if (ms > 0 && ms != m_durationMs) {
                m_durationMs = ms;
                emit durationChanged();
            }
        }
    }
}

void PlayerController::handleBusMessage(GstMessage *message)
{
    switch (GST_MESSAGE_TYPE(message)) {
    case GST_MESSAGE_EOS:
        next();
        break;
    case GST_MESSAGE_ERROR: {
        GError *error = nullptr;
        gchar *debug = nullptr;
        gst_message_parse_error(message, &error, &debug);
        const QString messageText = error ? QString::fromUtf8(error->message)
                                          : QStringLiteral("Error desconocido de GStreamer.");
        emit playbackError(messageText);
        if (error) g_error_free(error);
        g_free(debug);
        setPlaying(false);
        break;
    }
    case GST_MESSAGE_STATE_CHANGED:
        if (GST_MESSAGE_SRC(message) == GST_OBJECT(m_pipeline)) {
            GstState oldState;
            GstState newState;
            GstState pending;
            gst_message_parse_state_changed(message, &oldState, &newState, &pending);
            Q_UNUSED(oldState);
            Q_UNUSED(pending);
            setPlaying(newState == GST_STATE_PLAYING);
        }
        break;
    default:
        break;
    }
}

void PlayerController::loadLyricsForCurrentTrack()
{
    m_lyricEntries.clear();
    m_currentLyricLine.clear();
    m_lyricsSource.clear();
    m_lyricsText = QStringLiteral("No se encontraron letras locales para esta canción.\n\n"
                                  "Busca un .lrc o .txt con el mismo nombre del audio, "
                                  "junto a la canción o dentro de Lyrics / Letras.");

    const Track *track = m_model ? m_model->trackAt(m_currentIndex) : nullptr;
    if (!track) {
        emit lyricsChanged();
        return;
    }

    const QFileInfo audio(track->url.toLocalFile());
    QStringList baseNames;
    const auto addBaseName = [&baseNames](const QString &value) {
        const QString cleaned = value.trimmed();
        if (!cleaned.isEmpty() && !baseNames.contains(cleaned, Qt::CaseInsensitive))
            baseNames.push_back(cleaned);
    };
    addBaseName(audio.completeBaseName());
    addBaseName(track->title);
    if (!track->artist.trimmed().isEmpty() && !track->title.trimmed().isEmpty())
        addBaseName(track->artist + QStringLiteral(" - ") + track->title);

    QStringList candidates;
    const auto appendMatchingFiles = [&candidates, &baseNames](const QString &directoryPath) {
        const QDir directory(directoryPath);
        if (!directory.exists()) return;
        const QFileInfoList files = directory.entryInfoList(
            QDir::Files | QDir::Readable | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &baseName : baseNames) {
            for (const QString &extension : {QStringLiteral("lrc"), QStringLiteral("txt")}) {
                const QString expectedName = baseName + QLatin1Char('.') + extension;
                for (const QFileInfo &fileInfo : files) {
                    if (fileInfo.fileName().compare(expectedName, Qt::CaseInsensitive) == 0
                        && !candidates.contains(fileInfo.absoluteFilePath())) {
                        candidates.push_back(fileInfo.absoluteFilePath());
                    }
                }
            }
        }
    };

    const auto appendLyricsFolders = [&appendMatchingFiles](const QString &directoryPath) {
        const QDir directory(directoryPath);
        if (!directory.exists()) return;
        const QStringList acceptedNames{
            QStringLiteral("lyrics"), QStringLiteral("lyric"), QStringLiteral("lyryx"),
            QStringLiteral("letras")
        };
        const QFileInfoList subdirectories = directory.entryInfoList(
            QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable, QDir::Name);
        for (const QFileInfo &subdirectory : subdirectories) {
            if (acceptedNames.contains(subdirectory.fileName(), Qt::CaseInsensitive))
                appendMatchingFiles(subdirectory.absoluteFilePath());
        }
    };

    // Prefer files next to the audio, then look in Lyrics/Letras folders at
    // the audio directory and up to three parent levels (common album layouts).
    QString searchPath = audio.dir().absolutePath();
    for (int depth = 0; depth <= 3 && !searchPath.isEmpty(); ++depth) {
        appendMatchingFiles(searchPath);
        appendLyricsFolders(searchPath);
        if (depth == 0) {
            const QString appendedLrc = audio.absoluteFilePath() + QStringLiteral(".lrc");
            const QString appendedTxt = audio.absoluteFilePath() + QStringLiteral(".txt");
            if (QFileInfo::exists(appendedLrc) && !candidates.contains(appendedLrc)) candidates.push_back(appendedLrc);
            if (QFileInfo::exists(appendedTxt) && !candidates.contains(appendedTxt)) candidates.push_back(appendedTxt);
        }
        QDir parent(searchPath);
        if (!parent.cdUp()) break;
        const QString nextPath = parent.absolutePath();
        if (nextPath == searchPath) break;
        searchPath = nextPath;
    }

    for (const QString &candidate : candidates) {
        QFile file(candidate);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
        QString content = QString::fromUtf8(file.readAll());
        if (content.startsWith(QChar::ByteOrderMark)) content.remove(0, 1);
        content = content.trimmed();
        if (content.isEmpty()) continue;

        m_lyricsSource = QFileInfo(candidate).fileName();
        m_lyricsText = content;
        if (candidate.endsWith(QStringLiteral(".lrc"), Qt::CaseInsensitive)) {
            const QRegularExpression timestamp(QStringLiteral("\\[(\\d{1,2}):(\\d{2})(?:[.:](\\d{1,3}))?\\]"));
            const QStringList lines = content.split(QLatin1Char('\n'));
            for (const QString &line : lines) {
                auto matches = timestamp.globalMatch(line);
                QString lyric = line;
                lyric.remove(timestamp);
                lyric = lyric.trimmed();
                while (matches.hasNext()) {
                    const auto match = matches.next();
                    const qint64 minutes = match.captured(1).toLongLong();
                    const qint64 seconds = match.captured(2).toLongLong();
                    const QString fraction = match.captured(3);
                    qint64 fractionalMs = 0;
                    if (fraction.size() == 1) fractionalMs = fraction.toLongLong() * 100;
                    else if (fraction.size() == 2) fractionalMs = fraction.toLongLong() * 10;
                    else if (fraction.size() >= 3) fractionalMs = fraction.left(3).toLongLong();
                    m_lyricEntries.push_back({(minutes * 60 + seconds) * 1000 + fractionalMs, lyric});
                }
            }
            std::sort(m_lyricEntries.begin(), m_lyricEntries.end(),
                      [](const auto &a, const auto &b) { return a.first < b.first; });
        }
        break;
    }

    emit lyricsChanged();
    updateCurrentLyric(m_positionMs);
}

QString PlayerController::pathForIndex(int index) const
{
    return m_model ? m_model->pathAt(index) : QString();
}

int PlayerController::indexForPath(const QString &path) const
{
    return m_model ? m_model->indexOfPath(path) : -1;
}

bool PlayerController::pruneQueue()
{
    if (!m_model) {
        const bool changed = !m_queue.isEmpty();
        m_queue.clear();
        return changed;
    }
    bool changed = false;
    QSet<QString> seen;
    seen.reserve(m_queue.size());
    for (int i = 0; i < m_queue.size();) {
        const QString path = m_queue.at(i);
        if (indexForPath(path) < 0 || path == m_currentTrackPath || seen.contains(path)) {
            m_queue.removeAt(i);
            changed = true;
        } else {
            seen.insert(path);
            ++i;
        }
    }
    return changed;
}

void PlayerController::notifyQueueChanged(bool persist)
{
    m_queueItemsDirty = true;
    emit queueChanged();
    if (persist) scheduleQueueSave();
}

void PlayerController::scheduleQueueSave()
{
    if (m_queueSaveTimer) m_queueSaveTimer->start();
}

void PlayerController::saveQueue() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("player/queue"), m_queue);
    settings.setValue(QStringLiteral("player/queueManual"), m_queueManual);
}

void PlayerController::updateCurrentLyric(qint64 position)
{
    if (m_lyricEntries.isEmpty()) return;

    // LRC timestamps are sorted when loaded; binary search avoids rescanning
    // every preceding lyric line on each playback-position update.
    const auto it = std::upper_bound(
        m_lyricEntries.cbegin(), m_lyricEntries.cend(), position,
        [](qint64 value, const QPair<qint64, QString> &entry) {
            return value < entry.first;
        });
    const QString line = it == m_lyricEntries.cbegin() ? QString() : std::prev(it)->second;

    if (line != m_currentLyricLine) {
        m_currentLyricLine = line;
        emit lyricsChanged();
    }
}
