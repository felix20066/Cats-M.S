#pragma once

#include <QObject>
#include <QPair>
#include <QTimer>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVector>
#include <gst/gst.h>

#include "TrackModel.h"

class PlayerController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(bool audioEngineReady READ audioEngineReady CONSTANT)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentArtist READ currentArtist NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentAlbum READ currentAlbum NOTIFY currentTrackChanged)
    Q_PROPERTY(QUrl currentCoverUrl READ currentCoverUrl NOTIFY currentTrackChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentTrackChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(bool repeat READ repeat WRITE setRepeat NOTIFY repeatChanged)
    Q_PROPERTY(int queueCount READ queueCount NOTIFY queueChanged)
    Q_PROPERTY(int queueLimit READ queueLimit CONSTANT)
    Q_PROPERTY(bool queueFull READ queueFull NOTIFY queueChanged)
    Q_PROPERTY(QVariantList queueItems READ queueItems NOTIFY queueChanged)
    Q_PROPERTY(QString lyricsText READ lyricsText NOTIFY lyricsChanged)
    Q_PROPERTY(QString currentLyricLine READ currentLyricLine NOTIFY lyricsChanged)
    Q_PROPERTY(QString lyricsSource READ lyricsSource NOTIFY lyricsChanged)
    Q_PROPERTY(bool hasLyrics READ hasLyrics NOTIFY lyricsChanged)

public:
    explicit PlayerController(TrackModel *model, QObject *parent = nullptr);
    ~PlayerController() override;

    bool playing() const { return m_playing; }
    bool audioEngineReady() const { return m_pipeline != nullptr; }
    QString currentTitle() const;
    QString currentArtist() const;
    QString currentAlbum() const;
    QUrl currentCoverUrl() const;
    int currentIndex() const { return m_currentIndex; }
    double volume() const { return m_volume; }
    qint64 positionMs() const { return m_positionMs; }
    qint64 durationMs() const { return m_durationMs; }
    bool shuffle() const { return m_shuffle; }
    bool repeat() const { return m_repeat; }
    static constexpr int QueueLimit = 35;
    int queueCount() const { return m_queue.size(); }
    int queueLimit() const { return QueueLimit; }
    bool queueFull() const { return m_queue.size() >= QueueLimit; }
    QVariantList queueItems() const;
    QString lyricsText() const { return m_lyricsText; }
    QString currentLyricLine() const { return m_currentLyricLine; }
    QString lyricsSource() const { return m_lyricsSource; }
    bool hasLyrics() const { return !m_lyricsSource.isEmpty(); }

    Q_INVOKABLE void playAt(int index);
    Q_INVOKABLE void togglePlayback();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seek(qint64 positionMs);
    Q_INVOKABLE void enqueue(int index);
    Q_INVOKABLE void enqueueNext(int index);
    Q_INVOKABLE void removeFromQueue(int queuePosition);
    Q_INVOKABLE void moveQueueItem(int fromPosition, int toPosition);
    Q_INVOKABLE void moveQueueItemByPath(const QString &trackPath, int toPosition);
    Q_INVOKABLE void clearQueue();
    Q_INVOKABLE void playQueueAt(int queuePosition);

    void setVolume(double value);
    void setShuffle(bool value);
    void setRepeat(bool value);

signals:
    void playingChanged();
    void currentTrackChanged();
    void volumeChanged();
    void positionChanged();
    void durationChanged();
    void shuffleChanged();
    void repeatChanged();
    void queueChanged();
    void lyricsChanged();
    void playbackError(const QString &message);

private slots:
    void pollPosition();

private:
    void handleBusMessage(GstMessage *message);
    void setPlaying(bool value);
    void loadLyricsForCurrentTrack();
    void updateCurrentLyric(qint64 position);
    void saveQueue() const;
    void scheduleQueueSave();
    void notifyQueueChanged(bool persist = true);
    void startTrack(int index, bool rebuildQueue);
    void populateUpcomingTracks(int currentIndex);
    QString pathForIndex(int index) const;
    int indexForPath(const QString &path) const;
    bool pruneQueue();

    TrackModel *m_model{nullptr};
    GstElement *m_pipeline{nullptr};
    GstBus *m_bus{nullptr};
    QTimer *m_timer{nullptr};
    QTimer *m_queueSaveTimer{nullptr};
    bool m_playing{false};
    bool m_shuffle{false};
    bool m_repeat{false};
    bool m_queueManual{false};
    int m_currentIndex{-1};
    double m_volume{0.75};
    qint64 m_positionMs{0};
    qint64 m_durationMs{0};
    // Store canonical file paths, never row numbers: library sorting/removal
    // must not silently change which song each queue entry represents.
    QStringList m_queue;
    mutable QVariantList m_queueItemsCache;
    mutable bool m_queueItemsDirty{true};
    QString m_currentTrackPath;
    QString m_lyricsText{QStringLiteral("Selecciona una canción para consultar sus letras.")};
    QString m_currentLyricLine;
    QString m_lyricsSource;
    QVector<QPair<qint64, QString>> m_lyricEntries;
};
