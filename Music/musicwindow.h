#ifndef MUSICWINDOW_H
#define MUSICWINDOW_H

#include "commonpage.h"
#include "lrcpage.h"
#include "musiclist.h"
#include "volumetool.h"

#include <QMediaPlayer>
#include <QPoint>
#include <QPropertyAnimation>
#include <QSqlDatabase>
#include <QStringList>
#include <QUrl>
#include <QWidget>

class QCloseEvent;
class QMouseEvent;
class QProcess;
class QTimer;

QT_BEGIN_NAMESPACE
namespace Ui { class MusicWindow; }
QT_END_NAMESPACE

class MusicWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MusicWindow(QWidget *parent = nullptr);
    ~MusicWindow();
    bool isReady() const;
    bool startPlaybackSmokeTest(const QUrl &url);
    bool playbackSmokeTestPassed() const;
    QString playbackSmokeTestReport() const;

protected:
    void closeEvent(QCloseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private slots:
    void on_quit_clicked();
    void on_min_clicked();
    void on_max_clicked();
    void on_skin_clicked();
    void on_volume_clicked();
    void on_addLocal_clicked();

    void onNavigationItemClick(int pageId);
    void updateLikeMusicAndPage(bool isLike, const QString &musicId);
    void onLrcWordClicked();

    void onPlayMusic();
    void onPlayUpClicked();
    void onPlayDownClicked();
    void onPlaybackModeClicked();
    void onPlayAll(PageType pageType);
    void playMusicByIndex(CommonPage *page, int index);

    void setPlayerMuted(bool isMuted);
    void setPlayerVolume(int volume);

    void onPlayerStateChanged(QMediaPlayer::State state);
    void onPlayerMediaStatusChanged(QMediaPlayer::MediaStatus status);
    void onPlayerError(QMediaPlayer::Error error);
    void onDurationChanged(qint64 duration);
    void onPositionChanged(qint64 position);
    void onMusicSliderChanged(float ratio);
    void onMetaDataAvailableChanged(bool available);

    void onLibraryMetaDataAvailableChanged(bool available);
    void onLibraryMediaStatusChanged(QMediaPlayer::MediaStatus status);
    void onLibraryMetaDataTimeout();

private:
    void initUi();
    bool initSqlite();
    void initPlayer();
    void initMusicList();
    void connectSignalAndSlots();
    void updateNavigation(int pageId);
    void refreshCommonPages();
    bool saveMusicLibrary(bool notifyOnFailure = true);
    bool saveMusic(const Music &music, bool notifyOnFailure = true);
    void showPersistenceWarning(const QString &details);
    void rebuildPlaylist(CommonPage *page, int index, bool autoplay);
    void playAllMusicOfCommonPage(CommonPage *page, int index);
    void loadTrackAt(int index, bool autoplay);
    void prepareMediaForPlayback(const QUrl &sourceUrl, bool autoplay);
    void setPreparedMedia(const QUrl &mediaUrl, bool autoplay);
    QString compatibilityCachePath(const QUrl &sourceUrl) const;
    QString findFfmpegExecutable() const;
    bool requiresCompatibilityTranscode(const QUrl &sourceUrl) const;
    void startCompatibilityTranscode(const QUrl &sourceUrl, bool autoplay);
    void finishCompatibilityTranscode(QProcess *process, bool succeeded);
    void cancelCompatibilityTranscode();
    void playAdjacentTrack(int direction);
    void scheduleTrackFinished();
    void schedulePlaybackFailure(const QString &message);
    void updatePlaybackModeUi();
    void updateCurrentTrackUi(const QString &musicId);
    void recordCurrentTrackHistory();
    void queueLibraryMetaData(const QStringList &musicIds);
    void startNextLibraryMetaData();
    void finishLibraryMetaData(bool applyMetadata);
    bool libraryMetaDataMatchesCurrentTrack() const;
    CommonPage *pageForType(PageType pageType) const;

    Ui::MusicWindow *ui;
    QPoint dragPos;
    QSqlDatabase sqlite;
    MusicList musicList;

    VolumeTool *volumeTool;
    LrcPage *lrcPage;
    QPropertyAnimation *lrcPageAnimation;
    QMediaPlayer *player;
    QProcess *transcodeProcess;
    QMediaPlayer *libraryMetaDataPlayer;
    QTimer *libraryMetaDataTimer;

    enum class PlaybackMode {
        ListLoop,
        Random,
        CurrentItemLoop
    };

    CommonPage *currentPage;
    QStringList playlistMusicIds;
    QStringList libraryMetaDataQueue;
    QString libraryMetaDataMusicId;
    int currentIndex;
    qint64 totalTime;
    qint64 maximumPlaybackPosition;
    quint64 playbackGeneration;
    quint64 pendingEndGeneration;
    quint64 failedPlaybackGeneration;
    quint64 transcodeGeneration;
    PlaybackMode playbackMode;
    QUrl activePlaybackSourceUrl;
    QString transcodeOutputPath;
    QString transcodeTemporaryPath;
    QString lastPlaybackErrorText;
    bool transcodeAutoplay;
    bool isDrag;
    bool alternateSkin;
    bool initializationSucceeded;
    bool historyRecordedForCurrentTrack;
    bool libraryMetaDataChanged;
    bool persistenceWarningShown;
};

#endif // MUSICWINDOW_H
