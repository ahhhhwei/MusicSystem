#include "musicwindow.h"
#include "ui_musicwindow.h"
#include "artwork.h"
#include "navigationitem.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsDropShadowEffect>
#include <QImage>
#include <QLineEdit>
#include <QMediaMetaData>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNetworkRequest>
#include <QProcess>
#include <QRandomGenerator>
#include <QSettings>
#include <QSqlError>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QDebug>

namespace {

QString formatTime(qint64 milliseconds)
{
    const qint64 safeTime = qMax<qint64>(0, milliseconds);
    return QString("%1:%2")
        .arg(safeTime / 1000 / 60, 2, 10, QChar('0'))
        .arg(safeTime / 1000 % 60, 2, 10, QChar('0'));
}

QString metadataText(const QVariant &value)
{
    const QStringList values = value.toStringList();
    if (!values.isEmpty()) {
        return values.join(" / ").trimmed();
    }
    return value.toString().trimmed();
}

bool isAutomatedRun()
{
    const QStringList arguments = QCoreApplication::arguments();
    return QApplication::platformName() == QStringLiteral("offscreen")
        || arguments.contains(QStringLiteral("--smoke-test"))
        || arguments.contains(QStringLiteral("--playback-smoke"))
        || arguments.contains(QStringLiteral("--screenshot"));
}

void showStartupWarning(QWidget *parent, const QString &message)
{
    qWarning().noquote() << message;
    if (!isAutomatedRun()) {
        QMessageBox::warning(parent, QStringLiteral("MusicSystem"), message);
    }
}

} // namespace

MusicWindow::MusicWindow(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MusicWindow)
    , volumeTool(nullptr)
    , lrcPage(nullptr)
    , lrcPageAnimation(nullptr)
    , player(nullptr)
    , transcodeProcess(nullptr)
    , libraryMetaDataPlayer(nullptr)
    , libraryMetaDataTimer(nullptr)
    , currentPage(nullptr)
    , currentIndex(-1)
    , totalTime(0)
    , maximumPlaybackPosition(0)
    , playbackGeneration(0)
    , pendingEndGeneration(0)
    , failedPlaybackGeneration(0)
    , transcodeGeneration(0)
    , playbackMode(PlaybackMode::ListLoop)
    , transcodeAutoplay(false)
    , isDrag(false)
    , alternateSkin(false)
    , initializationSucceeded(false)
    , historyRecordedForCurrentTrack(false)
    , libraryMetaDataChanged(false)
    , persistenceWarningShown(false)
{
    ui->setupUi(this);
    initUi();
    const bool databaseReady = initSqlite();
    initPlayer();
    initMusicList();
    connectSignalAndSlots();
    initializationSucceeded = databaseReady
        && player && libraryMetaDataPlayer
        && !Artwork::defaultCover().isNull();
}

MusicWindow::~MusicWindow()
{
    cancelCompatibilityTranscode();
    if (libraryMetaDataTimer) {
        libraryMetaDataTimer->stop();
    }
    if (libraryMetaDataPlayer) {
        libraryMetaDataPlayer->stop();
        libraryMetaDataPlayer->disconnect(this);
    }
    if (player) {
        player->stop();
        player->disconnect(this);
    }
    saveMusicLibrary(false);
    QString connectionName;
    if (sqlite.isValid() && sqlite.isOpen()) {
        connectionName = sqlite.connectionName();
        sqlite.close();
    }
    sqlite = QSqlDatabase();
    if (!connectionName.isEmpty()) {
        QSqlDatabase::removeDatabase(connectionName);
    }
    delete ui;
}

bool MusicWindow::isReady() const
{
    return initializationSucceeded;
}

bool MusicWindow::startPlaybackSmokeTest(const QUrl &url)
{
    if (!url.isValid() || (url.isLocalFile()
        && (!QFileInfo(url.toLocalFile()).isFile()
            || !QFileInfo(url.toLocalFile()).isReadable()))) {
        return false;
    }

    QString musicId;
    const QStringList addedIds = musicList.addMusicsByUrl({url});
    if (!addedIds.isEmpty()) {
        musicId = addedIds.first();
    } else {
        for (MusicList::iterator music = musicList.begin();
             music != musicList.end(); ++music) {
            if (music->getMusicUrl() == url) {
                musicId = music->getMusicId();
                break;
            }
        }
    }
    if (musicId.isEmpty()) {
        return false;
    }

    player->setMuted(true);
    refreshCommonPages();
    const int index = ui->localPage->indexOfMusicId(musicId);
    if (index < 0) {
        return false;
    }
    rebuildPlaylist(ui->localPage, index, true);
    return currentIndex >= 0;
}

bool MusicWindow::playbackSmokeTestPassed() const
{
    return player
        && currentIndex >= 0
        && lastPlaybackErrorText.isEmpty()
        && failedPlaybackGeneration != playbackGeneration
        && (maximumPlaybackPosition > 0
            || player->state() == QMediaPlayer::PlayingState);
}

QString MusicWindow::playbackSmokeTestReport() const
{
    if (!player) {
        return QStringLiteral("player=null");
    }
    return QStringLiteral("state=%1 status=%2 error=%3 position=%4 duration=%5 "
                          "maxPosition=%6 generation=%7 failedGeneration=%8 "
                          "message=%9 url=%10")
        .arg(static_cast<int>(player->state()))
        .arg(static_cast<int>(player->mediaStatus()))
        .arg(static_cast<int>(player->error()))
        .arg(player->position())
        .arg(player->duration())
        .arg(maximumPlaybackPosition)
        .arg(playbackGeneration)
        .arg(failedPlaybackGeneration)
        .arg(lastPlaybackErrorText)
        .arg(player->currentMedia().request().url().toString());
}

void MusicWindow::initUi()
{
    setWindowFlag(Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    const QIcon appIcon = Artwork::applicationIcon();
    setWindowIcon(appIcon);
    setWindowTitle("MusicSystem");
    ui->max->setToolTip("最大化");

    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        QSystemTrayIcon *trayIcon = new QSystemTrayIcon(this);
        trayIcon->setIcon(appIcon);
        trayIcon->setToolTip("MusicSystem");

        QMenu *trayMenu = new QMenu(this);
        QAction *showAction = trayMenu->addAction("显示");
        QAction *exitAction = trayMenu->addAction("退出");
        connect(showAction, &QAction::triggered, this, [this]() {
            showNormal();
            raise();
            activateWindow();
        });
        connect(exitAction, &QAction::triggered, this, [this]() {
            saveMusicLibrary(true);
            QApplication::quit();
        });
        connect(trayIcon, &QSystemTrayIcon::activated, this,
                [this](QSystemTrayIcon::ActivationReason reason) {
                    if (reason == QSystemTrayIcon::DoubleClick
                        || reason == QSystemTrayIcon::Trigger) {
                        showNormal();
                        raise();
                        activateWindow();
                    }
                });
        trayIcon->setContextMenu(trayMenu);
        trayIcon->show();
    }

    QGraphicsDropShadowEffect *shadowEffect = new QGraphicsDropShadowEffect(this);
    shadowEffect->setOffset(0, 0);
    shadowEffect->setColor("#000000");
    shadowEffect->setBlurRadius(10);
    setGraphicsEffect(shadowEffect);

    ui->local->configure("本地曲库", 0);
    ui->like->configure("我的收藏", 1);
    ui->recent->configure("最近播放", 2);

    ui->stackedWidget->setCurrentWidget(ui->localPage);
    updateNavigation(0);

    ui->localPage->configure("本地曲库");
    ui->likePage->configure("我的收藏");
    ui->recentPage->configure("最近播放");

    ui->lineEdit->setPlaceholderText("搜索歌曲、歌手或专辑");
    ui->play->setText("▶");
    ui->playMode->setText("↻");
    ui->playMode->setToolTip("列表循环");
    ui->musicCover->setPixmap(Artwork::defaultCover(QSize(160, 160)));
    ui->musicCover->setScaledContents(true);

    volumeTool = new VolumeTool(this);

    lrcPage = new LrcPage(this);
    lrcPage->setGeometry(10, 10, lrcPage->width(), lrcPage->height());
    lrcPage->hide();

    lrcPageAnimation = new QPropertyAnimation(lrcPage, "geometry", this);
    lrcPageAnimation->setDuration(350);
    lrcPageAnimation->setStartValue(
        QRect(10, 10 + lrcPage->height(), lrcPage->width(), lrcPage->height()));
    lrcPageAnimation->setEndValue(
        QRect(10, 10, lrcPage->width(), lrcPage->height()));
}

bool MusicWindow::initSqlite()
{
    const QString dataDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataDirectory.isEmpty() || !QDir().mkpath(dataDirectory)) {
        showStartupWarning(this, QStringLiteral(
            "无法创建应用数据目录，音乐库不会被保存。"));
        return false;
    }

    const QString connectionName = "MusicSystemConnection";
    sqlite = QSqlDatabase::contains(connectionName)
        ? QSqlDatabase::database(connectionName)
        : QSqlDatabase::addDatabase("QSQLITE", connectionName);
    sqlite.setDatabaseName(QDir(dataDirectory).filePath("MusicSystem.db"));

    if (!sqlite.open()) {
        showStartupWarning(this, QStringLiteral("数据库打开失败：")
            + sqlite.lastError().text());
        return false;
    }

    QString migrationError;
    if (!MusicList::initializeDatabase(sqlite, &migrationError)) {
        showStartupWarning(this, QStringLiteral("初始化或升级音乐库失败：")
            + migrationError);
        sqlite.close();
        return false;
    }

    return true;
}

void MusicWindow::initPlayer()
{
    player = new QMediaPlayer(this);
    player->setVolume(20);

    connect(player, &QMediaPlayer::stateChanged,
            this, &MusicWindow::onPlayerStateChanged);
    connect(player, &QMediaPlayer::mediaStatusChanged,
            this, &MusicWindow::onPlayerMediaStatusChanged);
    connect(player, &QMediaPlayer::durationChanged,
            this, &MusicWindow::onDurationChanged);
    connect(player, &QMediaPlayer::positionChanged,
            this, &MusicWindow::onPositionChanged);
    connect(player, &QMediaPlayer::metaDataAvailableChanged,
            this, &MusicWindow::onMetaDataAvailableChanged);
    connect(player, QOverload<QMediaPlayer::Error>::of(&QMediaPlayer::error),
            this, &MusicWindow::onPlayerError);

    libraryMetaDataPlayer = new QMediaPlayer(this);
    libraryMetaDataTimer = new QTimer(this);
    libraryMetaDataTimer->setSingleShot(true);
    connect(libraryMetaDataPlayer, &QMediaPlayer::metaDataAvailableChanged,
            this, &MusicWindow::onLibraryMetaDataAvailableChanged);
    connect(libraryMetaDataPlayer, &QMediaPlayer::mediaStatusChanged,
            this, &MusicWindow::onLibraryMediaStatusChanged);
    connect(libraryMetaDataTimer, &QTimer::timeout,
            this, &MusicWindow::onLibraryMetaDataTimeout);
}

void MusicWindow::initMusicList()
{
    ui->likePage->setMusicListType(LIKE_PAGE);
    ui->localPage->setMusicListType(LOCAL_PAGE);
    ui->recentPage->setMusicListType(HISTORY_PAGE);

    if (sqlite.isValid() && sqlite.isOpen()) {
        musicList.readFromDB(sqlite);
    }
    refreshCommonPages();

    currentPage = ui->localPage;
    rebuildPlaylist(currentPage, -1, false);
}

void MusicWindow::connectSignalAndSlots()
{
    connect(ui->like, &NavigationItem::activated, this, &MusicWindow::onNavigationItemClick);
    connect(ui->local, &NavigationItem::activated, this, &MusicWindow::onNavigationItemClick);
    connect(ui->recent, &NavigationItem::activated, this, &MusicWindow::onNavigationItemClick);

    connect(ui->likePage, &CommonPage::favoriteChanged,
            this, &MusicWindow::updateLikeMusicAndPage);
    connect(ui->localPage, &CommonPage::favoriteChanged,
            this, &MusicWindow::updateLikeMusicAndPage);
    connect(ui->recentPage, &CommonPage::favoriteChanged,
            this, &MusicWindow::updateLikeMusicAndPage);

    connect(ui->play, &QPushButton::clicked, this, &MusicWindow::onPlayMusic);
    connect(ui->playUp, &QPushButton::clicked, this, &MusicWindow::onPlayUpClicked);
    connect(ui->playDown, &QPushButton::clicked, this, &MusicWindow::onPlayDownClicked);
    connect(ui->playMode, &QPushButton::clicked,
            this, &MusicWindow::onPlaybackModeClicked);

    connect(ui->likePage, &CommonPage::playAll, this, &MusicWindow::onPlayAll);
    connect(ui->localPage, &CommonPage::playAll, this, &MusicWindow::onPlayAll);
    connect(ui->recentPage, &CommonPage::playAll, this, &MusicWindow::onPlayAll);
    connect(ui->likePage, &CommonPage::playMusicByIndex,
            this, &MusicWindow::playMusicByIndex);
    connect(ui->localPage, &CommonPage::playMusicByIndex,
            this, &MusicWindow::playMusicByIndex);
    connect(ui->recentPage, &CommonPage::playMusicByIndex,
            this, &MusicWindow::playMusicByIndex);

    connect(ui->lrcWord, &QPushButton::clicked,
            this, &MusicWindow::onLrcWordClicked);
    connect(volumeTool, &VolumeTool::setMusicMuted,
            this, &MusicWindow::setPlayerMuted);
    connect(volumeTool, &VolumeTool::setMusicVolume,
            this, &MusicWindow::setPlayerVolume);
    connect(ui->progressBar, &MusicSlider::seekRequested,
            this, &MusicWindow::onMusicSliderChanged);

    connect(ui->lineEdit, &QLineEdit::textChanged, this,
            [this](const QString &text) {
                ui->likePage->setFilterText(text, musicList);
                ui->localPage->setFilterText(text, musicList);
                ui->recentPage->setFilterText(text, musicList);
            });
}

void MusicWindow::updateNavigation(int pageId)
{
    const QList<NavigationItem *> buttons = findChildren<NavigationItem *>();
    for (NavigationItem *button : buttons) {
        button->setSelected(button->pageId() == pageId);
    }
}

void MusicWindow::refreshCommonPages()
{
    ui->likePage->refresh(musicList);
    ui->localPage->refresh(musicList);
    ui->recentPage->refresh(musicList);
}

bool MusicWindow::saveMusicLibrary(bool notifyOnFailure)
{
    if (!sqlite.isValid() || !sqlite.isOpen()) {
        return false;
    }
    if (!musicList.writeToDB(sqlite)) {
        if (notifyOnFailure) {
            showPersistenceWarning(sqlite.lastError().text());
        }
        return false;
    }
    return true;
}

bool MusicWindow::saveMusic(const Music &music, bool notifyOnFailure)
{
    if (!sqlite.isValid() || !sqlite.isOpen()) {
        return false;
    }
    if (!music.saveToDatabase(sqlite)) {
        if (notifyOnFailure) {
            showPersistenceWarning(sqlite.lastError().text());
        }
        return false;
    }
    return true;
}

void MusicWindow::showPersistenceWarning(const QString &details)
{
    if (persistenceWarningShown) {
        return;
    }
    persistenceWarningShown = true;
    const QString suffix = details.trimmed().isEmpty()
        ? QString()
        : "\n\n" + details.trimmed();
    QMessageBox::warning(this, "MusicSystem",
                         "音乐库保存失败，本次修改可能无法保留。" + suffix);
}

void MusicWindow::closeEvent(QCloseEvent *event)
{
    if (event->spontaneous() && QSystemTrayIcon::isSystemTrayAvailable()) {
        hide();
        event->ignore();
        return;
    }
    saveMusicLibrary(true);
    event->accept();
}

void MusicWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (!isMaximized() && isDrag && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPos() - dragPos);
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void MusicWindow::mousePressEvent(QMouseEvent *event)
{
    const QRect headerRect(ui->head->mapTo(this, QPoint(0, 0)), ui->head->size());
    if (!isMaximized() && event->button() == Qt::LeftButton
        && headerRect.contains(event->pos())) {
        isDrag = true;
        dragPos = event->globalPos() - frameGeometry().topLeft();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void MusicWindow::mouseReleaseEvent(QMouseEvent *event)
{
    isDrag = false;
    QWidget::mouseReleaseEvent(event);
}

void MusicWindow::on_quit_clicked()
{
    saveMusicLibrary(true);
    QApplication::quit();
}

void MusicWindow::on_min_clicked()
{
    showMinimized();
}

void MusicWindow::on_max_clicked()
{
    if (isMaximized()) {
        showNormal();
        ui->max->setText("□");
        ui->max->setToolTip("最大化");
    } else {
        showMaximized();
        ui->max->setText("❐");
        ui->max->setToolTip("还原");
    }
}

void MusicWindow::on_skin_clicked()
{
    alternateSkin = !alternateSkin;
    const QString sidebarColor = alternateSkin ? "#E6FFFB" : "#F1F5F9";
    const QString contentColor = alternateSkin ? "#F0FDFA" : "#FFFFFF";
    const QString controlColor = alternateSkin ? "#F0FDFA" : "#FFFFFF";

    ui->headLeft->setStyleSheet(
        QString("#headLeft{background-color:%1;border-top-left-radius:14px;}")
            .arg(sidebarColor));
    ui->bodyLeft->setStyleSheet(
        QString("#bodyLeft{background-color:%1;}").arg(sidebarColor));
    ui->headRight->setStyleSheet(
        QString("#headRight{background-color:%1;border-top-right-radius:14px;}"
                "#headRight QPushButton{border:none;border-radius:8px;"
                "background:#F1F5F9;color:#334155;font-size:16px;}"
                "#headRight QPushButton:hover{background:#E2E8F0;}"
                "#quit:hover{background:#FEE2E2;color:#B91C1C;}")
            .arg(contentColor));
    ui->stackedWidget->setStyleSheet(
        QString("#stackedWidget{background-color:%1;}").arg(contentColor));
    ui->controlBox->setStyleSheet(
        QString("#controlBox{background-color:%1;border-top:1px solid #E2E8F0;"
                "border-bottom-left-radius:14px;border-bottom-right-radius:14px;}"
                "#controlBox QPushButton{border:none;border-radius:8px;"
                "background:#F1F5F9;color:#0F172A;font-weight:600;}"
                "#controlBox QPushButton:hover{background:#CCFBF1;color:#0F766E;}"
                "#playMode,#playUp,#play,#playDown{font-size:16px;}"
                "#play{background:#14B8A6;color:white;border-radius:22px;}"
                "#play:hover{background:#0F766E;}")
            .arg(controlColor));
}

void MusicWindow::onNavigationItemClick(int pageId)
{
    if (pageId < 0 || pageId >= ui->stackedWidget->count()) {
        return;
    }
    ui->stackedWidget->setCurrentIndex(pageId);
    updateNavigation(pageId);
    isDrag = false;
}

void MusicWindow::updateLikeMusicAndPage(bool isLike, const QString &musicId)
{
    MusicList::iterator music = musicList.findMusicByMusicId(musicId);
    if (music == musicList.end()) {
        return;
    }
    music->setIsLike(isLike);
    refreshCommonPages();
    saveMusic(*music, true);
}

void MusicWindow::on_volume_clicked()
{
    const QPoint buttonPosition = ui->volume->mapToGlobal(QPoint(0, 0));
    const int x = buttonPosition.x() + ui->volume->width() / 2
        - volumeTool->width() / 2;
    const int y = buttonPosition.y() - volumeTool->height() + 10;
    volumeTool->move(x, y);
    volumeTool->show();
}

void MusicWindow::on_addLocal_clicked()
{
    QSettings settings;
    QString initialDirectory = settings.value("library/lastDirectory").toString();
    if (initialDirectory.isEmpty() || !QDir(initialDirectory).exists()) {
        initialDirectory = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    }
    if (initialDirectory.isEmpty()) {
        initialDirectory = QDir::homePath();
    }

    const QList<QUrl> selectedFiles = QFileDialog::getOpenFileUrls(
        this,
        "添加本地音乐",
        QUrl::fromLocalFile(initialDirectory),
        "音频文件 (*.mp3 *.flac *.wav *.m4a *.aac *.ogg *.wma);;所有文件 (*)");
    if (selectedFiles.isEmpty()) {
        return;
    }

    settings.setValue("library/lastDirectory",
                      QFileInfo(selectedFiles.first().toLocalFile()).absolutePath());
    const QStringList addedIds = musicList.addMusicsByUrl(selectedFiles);
    if (addedIds.isEmpty()) {
        QMessageBox::information(this, "MusicSystem",
                                 "没有添加新歌曲；文件可能已存在或格式不受支持。");
        return;
    }

    queueLibraryMetaData(addedIds);

    refreshCommonPages();
    onNavigationItemClick(0);

    if (!currentPage) {
        currentPage = ui->localPage;
    }
    if (currentPage == ui->localPage) {
        for (const QString &musicId : addedIds) {
            if (ui->localPage->indexOfMusicId(musicId) < 0
                || playlistMusicIds.contains(musicId)) {
                continue;
            }
            playlistMusicIds.append(musicId);
        }
    }

    saveMusicLibrary(true);
}

void MusicWindow::onLrcWordClicked()
{
    lrcPageAnimation->stop();
    lrcPage->setGeometry(lrcPageAnimation->startValue().toRect());
    lrcPage->show();
    lrcPage->raise();
    lrcPageAnimation->start();
}

void MusicWindow::onPlayMusic()
{
    if (playlistMusicIds.isEmpty() && currentPage) {
        rebuildPlaylist(currentPage, -1, false);
    }
    if (playlistMusicIds.isEmpty()) {
        QMessageBox::information(this, "MusicSystem", "播放列表为空，请先添加本地音乐。");
        return;
    }

    if (player->state() == QMediaPlayer::PlayingState) {
        player->pause();
        return;
    }

    if (transcodeProcess
        && transcodeProcess->state() != QProcess::NotRunning) {
        ui->musicName->setToolTip("正在准备兼容音频，请稍候……");
        return;
    }

    if (currentIndex < 0 || currentIndex >= playlistMusicIds.size()) {
        loadTrackAt(0, true);
        return;
    }

    const MusicList::iterator music =
        musicList.findMusicByMusicId(playlistMusicIds.at(currentIndex));
    if (music == musicList.end()) {
        schedulePlaybackFailure(QStringLiteral("歌曲记录已失效，请刷新播放列表。"));
        return;
    }

    if (activePlaybackSourceUrl != music->getMusicUrl()
        || player->mediaStatus() == QMediaPlayer::InvalidMedia
        || failedPlaybackGeneration == playbackGeneration) {
        loadTrackAt(currentIndex, true);
        return;
    }
    player->play();
}

void MusicWindow::onPlayUpClicked()
{
    playAdjacentTrack(-1);
}

void MusicWindow::onPlayDownClicked()
{
    playAdjacentTrack(1);
}

void MusicWindow::onPlaybackModeClicked()
{
    if (playbackMode == PlaybackMode::ListLoop) {
        playbackMode = PlaybackMode::Random;
    } else if (playbackMode == PlaybackMode::Random) {
        playbackMode = PlaybackMode::CurrentItemLoop;
    } else {
        playbackMode = PlaybackMode::ListLoop;
    }
    updatePlaybackModeUi();
}

CommonPage *MusicWindow::pageForType(PageType pageType) const
{
    switch (pageType) {
    case LIKE_PAGE:
        return ui->likePage;
    case LOCAL_PAGE:
        return ui->localPage;
    case HISTORY_PAGE:
        return ui->recentPage;
    }
    return nullptr;
}

void MusicWindow::onPlayAll(PageType pageType)
{
    CommonPage *page = pageForType(pageType);
    if (!page || page->musicCount() == 0) {
        QMessageBox::information(this, "MusicSystem", "当前列表没有可播放的歌曲。");
        return;
    }
    playAllMusicOfCommonPage(page, 0);
}

void MusicWindow::rebuildPlaylist(CommonPage *page, int index, bool autoplay)
{
    if (!page) {
        return;
    }

    const QString requestedId = page->getMusicIdByIndex(index);
    cancelCompatibilityTranscode();
    player->stop();
    player->setMedia(QMediaContent());
    ++playbackGeneration;
    pendingEndGeneration = 0;
    currentPage = page;
    currentIndex = -1;
    activePlaybackSourceUrl = QUrl();
    playlistMusicIds.clear();

    const QStringList requestedIds = page->musicIds();
    for (const QString &musicId : requestedIds) {
        MusicList::iterator music = musicList.findMusicByMusicId(musicId);
        if (music != musicList.end()) {
            playlistMusicIds.append(musicId);
        }
    }

    if (playlistMusicIds.isEmpty()) {
        updateCurrentTrackUi(QString());
        return;
    }

    int actualIndex = requestedId.isEmpty()
        ? -1
        : playlistMusicIds.indexOf(requestedId);
    if (autoplay && actualIndex < 0) {
        actualIndex = 0;
    }
    if (actualIndex >= 0) {
        loadTrackAt(actualIndex, autoplay);
    }
}

void MusicWindow::playAllMusicOfCommonPage(CommonPage *page, int index)
{
    rebuildPlaylist(page, index, true);
}

void MusicWindow::playMusicByIndex(CommonPage *page, int index)
{
    if (!page || index < 0 || index >= page->musicCount()) {
        return;
    }
    playAllMusicOfCommonPage(page, index);
}

void MusicWindow::loadTrackAt(int index, bool autoplay)
{
    if (index < 0 || index >= playlistMusicIds.size()) {
        return;
    }

    const QString musicId = playlistMusicIds.at(index);
    const MusicList::iterator music = musicList.findMusicByMusicId(musicId);
    if (music == musicList.end()) {
        schedulePlaybackFailure(QStringLiteral("歌曲记录已失效，请刷新播放列表。"));
        return;
    }

    const QUrl mediaUrl = music->getMusicUrl();
    if (!mediaUrl.isValid()
        || (mediaUrl.isLocalFile()
            && (!QFileInfo(mediaUrl.toLocalFile()).isFile()
                || !QFileInfo(mediaUrl.toLocalFile()).isReadable()))) {
        currentIndex = index;
        updateCurrentTrackUi(musicId);
        ++playbackGeneration;
        schedulePlaybackFailure(QStringLiteral("音频文件不存在或无法读取。"));
        return;
    }

    cancelCompatibilityTranscode();
    player->stop();
    player->setMedia(QMediaContent());
    ++playbackGeneration;
    pendingEndGeneration = 0;
    maximumPlaybackPosition = 0;
    lastPlaybackErrorText.clear();
    currentIndex = index;
    historyRecordedForCurrentTrack = false;
    activePlaybackSourceUrl = mediaUrl;
    updateCurrentTrackUi(musicId);
    prepareMediaForPlayback(mediaUrl, autoplay);
}

void MusicWindow::prepareMediaForPlayback(const QUrl &sourceUrl, bool autoplay)
{
    if (requiresCompatibilityTranscode(sourceUrl)) {
        const QString cachedPath = compatibilityCachePath(sourceUrl);
        const QFileInfo cachedFile(cachedPath);
        if (cachedFile.isFile() && cachedFile.isReadable()
            && cachedFile.size() > 1024) {
            setPreparedMedia(QUrl::fromLocalFile(cachedPath), autoplay);
            return;
        }
        startCompatibilityTranscode(sourceUrl, autoplay);
        return;
    }
    setPreparedMedia(sourceUrl, autoplay);
}

void MusicWindow::setPreparedMedia(const QUrl &mediaUrl, bool autoplay)
{
    if (!mediaUrl.isValid()) {
        schedulePlaybackFailure(QStringLiteral("准备后的音频地址无效。"));
        return;
    }
    player->setMedia(mediaUrl);
    if (autoplay) {
        player->play();
    }
}

bool MusicWindow::requiresCompatibilityTranscode(const QUrl &sourceUrl) const
{
    if (!sourceUrl.isLocalFile()) {
        return false;
    }
    const QString suffix = QFileInfo(sourceUrl.toLocalFile()).suffix().toLower();
    return suffix != QStringLiteral("mp3")
        && suffix != QStringLiteral("wav");
}

QString MusicWindow::compatibilityCachePath(const QUrl &sourceUrl) const
{
    const QFileInfo source(sourceUrl.toLocalFile());
    QString sourceIdentity = source.canonicalFilePath();
    if (sourceIdentity.isEmpty()) {
        sourceIdentity = source.absoluteFilePath();
    }
    sourceIdentity += QStringLiteral("|%1|%2|compat-mp3-cbr-v1")
        .arg(source.size())
        .arg(source.lastModified().toMSecsSinceEpoch());
    const QString key = QString::fromLatin1(
        QCryptographicHash::hash(sourceIdentity.toUtf8(),
                                 QCryptographicHash::Sha256).toHex());

    QString cacheRoot = QStandardPaths::writableLocation(
        QStandardPaths::CacheLocation);
    if (cacheRoot.isEmpty()) {
        cacheRoot = QStandardPaths::writableLocation(
            QStandardPaths::TempLocation);
    }
    return QDir(cacheRoot).filePath(
        QStringLiteral("compatible-audio/%1.mp3").arg(key));
}

QString MusicWindow::findFfmpegExecutable() const
{
    const QString bundled = QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("ffmpeg.exe"));
    if (QFileInfo(bundled).isExecutable()) {
        return bundled;
    }
    return QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
}

void MusicWindow::startCompatibilityTranscode(const QUrl &sourceUrl, bool autoplay)
{
    const QString ffmpeg = findFfmpegExecutable();
    if (ffmpeg.isEmpty()) {
        schedulePlaybackFailure(
            QStringLiteral("系统播放器不支持该格式，且未找到 FFmpeg。"
                           "请安装 FFmpeg 或改用 MP3/WAV 文件。"));
        return;
    }

    const QString outputPath = compatibilityCachePath(sourceUrl);
    const QFileInfo outputInfo(outputPath);
    if (!QDir().mkpath(outputInfo.absolutePath())) {
        schedulePlaybackFailure(QStringLiteral("无法创建音频兼容缓存目录。"));
        return;
    }

    cancelCompatibilityTranscode();
    QProcess *process = new QProcess(this);
    transcodeProcess = process;
    transcodeGeneration = playbackGeneration;
    transcodeAutoplay = autoplay;
    transcodeOutputPath = outputPath;
    transcodeTemporaryPath = outputPath
        + QStringLiteral(".%1.%2.part.mp3")
              .arg(QCoreApplication::applicationPid())
              .arg(playbackGeneration);
    QFile::remove(transcodeTemporaryPath);

    ui->musicName->setToolTip("正在准备兼容音频，请稍候……");
    ui->musicSinger->setText("正在准备音频，请稍候……");
    const QStringList arguments = {
        QStringLiteral("-hide_banner"),
        QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-nostdin"), QStringLiteral("-y"),
        QStringLiteral("-i"), sourceUrl.toLocalFile(),
        QStringLiteral("-vn"),
        QStringLiteral("-c:a"), QStringLiteral("libmp3lame"),
        QStringLiteral("-b:a"), QStringLiteral("192k"),
        transcodeTemporaryPath
    };
    connect(process,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, process](int exitCode, QProcess::ExitStatus status) {
        finishCompatibilityTranscode(
            process, status == QProcess::NormalExit && exitCode == 0);
    });
    connect(process, &QProcess::errorOccurred, this,
            [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            finishCompatibilityTranscode(process, false);
        }
    });
    process->start(ffmpeg, arguments, QIODevice::ReadOnly);
}

void MusicWindow::finishCompatibilityTranscode(QProcess *process, bool succeeded)
{
    if (!process || process != transcodeProcess) {
        if (process) {
            process->deleteLater();
        }
        return;
    }

    const quint64 generation = transcodeGeneration;
    const bool autoplay = transcodeAutoplay;
    const QString outputPath = transcodeOutputPath;
    const QString temporaryPath = transcodeTemporaryPath;
    const QString processDetails =
        QString::fromLocal8Bit(process->readAllStandardError()).trimmed();
    transcodeProcess = nullptr;
    process->deleteLater();

    if (generation != playbackGeneration) {
        QFile::remove(temporaryPath);
        return;
    }

    const QFileInfo temporaryFile(temporaryPath);
    if (succeeded && temporaryFile.isFile() && temporaryFile.size() > 1024) {
        if (QFileInfo::exists(outputPath)) {
            QFile::remove(outputPath);
        }
        if (QFile::rename(temporaryPath, outputPath)) {
            ui->musicName->setToolTip(QString());
            if (currentIndex >= 0 && currentIndex < playlistMusicIds.size()) {
                const MusicList::iterator music = musicList.findMusicByMusicId(
                    playlistMusicIds.at(currentIndex));
                if (music != musicList.end()) {
                    ui->musicSinger->setText(music->getMusicSinger());
                }
            }
            setPreparedMedia(QUrl::fromLocalFile(outputPath), autoplay);
            return;
        }
    }

    QFile::remove(temporaryPath);
    const QString details = processDetails.left(240);
    schedulePlaybackFailure(details.isEmpty()
        ? QStringLiteral("音频兼容转换失败，当前歌曲无法播放。")
        : QStringLiteral("音频兼容转换失败：%1").arg(details));
}

void MusicWindow::cancelCompatibilityTranscode()
{
    if (!transcodeProcess) {
        return;
    }
    QProcess *process = transcodeProcess;
    transcodeProcess = nullptr;
    process->disconnect(this);
    if (process->state() != QProcess::NotRunning) {
        process->kill();
        process->waitForFinished(500);
    }
    process->deleteLater();
    if (!transcodeTemporaryPath.isEmpty()) {
        QFile::remove(transcodeTemporaryPath);
    }
}

void MusicWindow::playAdjacentTrack(int direction)
{
    const int count = playlistMusicIds.size();
    if (count <= 0) {
        return;
    }

    int nextIndex = currentIndex;
    if (playbackMode == PlaybackMode::Random && count > 1) {
        do {
            nextIndex = QRandomGenerator::global()->bounded(count);
        } while (nextIndex == currentIndex);
    } else if (currentIndex < 0 || currentIndex >= count) {
        nextIndex = direction < 0 ? count - 1 : 0;
    } else {
        nextIndex = (currentIndex + (direction < 0 ? -1 : 1) + count) % count;
    }
    loadTrackAt(nextIndex, true);
}

void MusicWindow::scheduleTrackFinished()
{
    const quint64 generation = playbackGeneration;
    if (generation == 0 || pendingEndGeneration == generation
        || failedPlaybackGeneration == generation) {
        return;
    }
    pendingEndGeneration = generation;

    QTimer::singleShot(0, this, [this, generation]() {
        if (generation != playbackGeneration
            || pendingEndGeneration != generation) {
            return;
        }
        pendingEndGeneration = 0;

        // A backend that reports an immediate end without ever advancing is
        // effectively a decode failure. Do not spin through the entire list.
        if (maximumPlaybackPosition < 500) {
            schedulePlaybackFailure(
                QStringLiteral("音频解码失败，已停止播放以避免列表高速循环。"));
            return;
        }

        if (playlistMusicIds.isEmpty()) {
            return;
        }
        if (playbackMode == PlaybackMode::CurrentItemLoop
            && currentIndex >= 0) {
            loadTrackAt(currentIndex, true);
        } else {
            playAdjacentTrack(1);
        }
    });
}

void MusicWindow::schedulePlaybackFailure(const QString &message)
{
    const quint64 generation = playbackGeneration;
    if (generation == 0 || failedPlaybackGeneration == generation) {
        return;
    }
    failedPlaybackGeneration = generation;
    lastPlaybackErrorText = message.trimmed().isEmpty()
        ? QStringLiteral("当前音频无法播放。")
        : message.trimmed();

    // QMediaPlayer can emit errors from inside its backend callback. Deferring
    // stop() avoids re-entering Qt Multimedia while it is unwinding that call.
    QTimer::singleShot(0, this, [this, generation]() {
        if (generation != playbackGeneration
            || failedPlaybackGeneration != generation) {
            return;
        }
        pendingEndGeneration = 0;
        player->stop();
        ui->play->setText("▶");
        ui->musicName->setToolTip(lastPlaybackErrorText);
        ui->musicSinger->setText("无法播放（将鼠标移到歌名查看原因）");
        qWarning() << "播放器已安全停止:" << lastPlaybackErrorText;
    });
}

void MusicWindow::updatePlaybackModeUi()
{
    if (playbackMode == PlaybackMode::ListLoop) {
        ui->playMode->setText("↻");
        ui->playMode->setToolTip("列表循环");
    } else if (playbackMode == PlaybackMode::Random) {
        ui->playMode->setText("随机");
        ui->playMode->setToolTip("随机播放");
    } else {
        ui->playMode->setText("单曲");
        ui->playMode->setToolTip("单曲循环");
    }
}

void MusicWindow::setPlayerMuted(bool isMuted)
{
    player->setMuted(isMuted);
}

void MusicWindow::setPlayerVolume(int volume)
{
    player->setVolume(qBound(0, volume, 100));
}

void MusicWindow::onPlayerStateChanged(QMediaPlayer::State state)
{
    ui->play->setText(state == QMediaPlayer::PlayingState ? "Ⅱ" : "▶");
    if (state == QMediaPlayer::PlayingState) {
        recordCurrentTrackHistory();
    }
}

void MusicWindow::onPlayerMediaStatusChanged(QMediaPlayer::MediaStatus status)
{
    if ((status == QMediaPlayer::LoadedMedia
         || status == QMediaPlayer::BufferedMedia)
        && player->state() == QMediaPlayer::PlayingState) {
        recordCurrentTrackHistory();
    } else if (status == QMediaPlayer::EndOfMedia) {
        scheduleTrackFinished();
    } else if (status == QMediaPlayer::InvalidMedia) {
        const QString message = player->errorString().isEmpty()
            ? QStringLiteral("当前音频格式不受系统解码器支持。")
            : player->errorString();
        schedulePlaybackFailure(message);
    }
}

void MusicWindow::onPlayerError(QMediaPlayer::Error error)
{
    if (error == QMediaPlayer::NoError) {
        return;
    }
    const QString errorText = player->errorString().isEmpty()
        ? QStringLiteral("当前音频无法播放")
        : player->errorString();
    schedulePlaybackFailure(errorText);
}

void MusicWindow::recordCurrentTrackHistory()
{
    if (historyRecordedForCurrentTrack
        || currentIndex < 0 || currentIndex >= playlistMusicIds.size()) {
        return;
    }

    MusicList::iterator music =
        musicList.findMusicByMusicId(playlistMusicIds.at(currentIndex));
    if (music == musicList.end()) {
        return;
    }

    historyRecordedForCurrentTrack = true;
    music->setIsHistory(true);
    music->setLastPlayedAt(QDateTime::currentMSecsSinceEpoch());
    ui->recentPage->refresh(musicList);
    saveMusic(*music, true);
}

void MusicWindow::updateCurrentTrackUi(const QString &musicId)
{
    totalTime = 0;
    ui->currentTime->setText("00:00");
    ui->totalTime->setText("00:00");
    ui->progressBar->setStep(0.0f);

    const QPixmap defaultCover = Artwork::defaultCover(QSize(320, 320));
    ui->musicCover->setPixmap(defaultCover);
    if (currentPage) {
        currentPage->setMusicImage(defaultCover);
    }

    MusicList::iterator music = musicList.findMusicByMusicId(musicId);
    if (music == musicList.end()) {
        ui->musicName->setText("暂无歌曲");
        ui->musicSinger->setText("请添加本地音乐");
        lrcPage->setTrackInfo("暂无歌曲", "");
        lrcPage->parseLrcFile(QString());
        return;
    }

    ui->musicName->setText(music->getMusicName());
    ui->musicSinger->setText(music->getMusicSinger());
    ui->musicName->setToolTip(QString());
    lrcPage->setTrackInfo(music->getMusicName(), music->getMusicSinger());
    lrcPage->parseLrcFile(music->getLrcFilePath());
}

void MusicWindow::onDurationChanged(qint64 duration)
{
    totalTime = qMax<qint64>(0, duration);
    ui->totalTime->setText(formatTime(totalTime));
}

void MusicWindow::onPositionChanged(qint64 position)
{
    maximumPlaybackPosition = qMax(maximumPlaybackPosition, position);
    ui->currentTime->setText(formatTime(position));
    ui->progressBar->setStep(totalTime > 0
        ? position / static_cast<float>(totalTime)
        : 0.0f);

    if (currentIndex >= 0 && currentIndex < playlistMusicIds.size()) {
        lrcPage->showLrcWordLine(position);
    }
}

void MusicWindow::onMusicSliderChanged(float ratio)
{
    if (totalTime <= 0) {
        return;
    }
    const qint64 position = qRound64(totalTime * qBound(0.0f, ratio, 1.0f));
    player->setPosition(position);
}

void MusicWindow::onMetaDataAvailableChanged(bool available)
{
    if (!available || currentIndex < 0
        || currentIndex >= playlistMusicIds.size()) {
        return;
    }

    const QVariant coverValue = player->metaData(QMediaMetaData::ThumbnailImage);
    const QImage coverImage = coverValue.value<QImage>();
    if (coverImage.isNull()) {
        return;
    }

    const QPixmap cover = QPixmap::fromImage(coverImage);
    ui->musicCover->setPixmap(cover);
    if (currentPage) {
        currentPage->setMusicImage(cover);
    }
}

void MusicWindow::queueLibraryMetaData(const QStringList &musicIds)
{
    for (const QString &musicId : musicIds) {
        if (!musicId.isEmpty() && !libraryMetaDataQueue.contains(musicId)
            && musicId != libraryMetaDataMusicId) {
            libraryMetaDataQueue.append(musicId);
        }
    }
    startNextLibraryMetaData();
}

void MusicWindow::startNextLibraryMetaData()
{
    if (!libraryMetaDataMusicId.isEmpty()) {
        return;
    }

    while (!libraryMetaDataQueue.isEmpty()) {
        libraryMetaDataMusicId = libraryMetaDataQueue.takeFirst();
        const MusicList::iterator music =
            musicList.findMusicByMusicId(libraryMetaDataMusicId);
        if (music == musicList.end()) {
            libraryMetaDataMusicId.clear();
            continue;
        }

        libraryMetaDataTimer->start(2000);
        libraryMetaDataPlayer->setMedia(music->getMusicUrl());
        if (libraryMetaDataPlayer->isMetaDataAvailable()
            && libraryMetaDataMatchesCurrentTrack()) {
            finishLibraryMetaData(true);
        }
        return;
    }

    if (libraryMetaDataChanged) {
        libraryMetaDataChanged = false;
        refreshCommonPages();
    }
}

void MusicWindow::finishLibraryMetaData(bool applyMetadata)
{
    if (libraryMetaDataMusicId.isEmpty()) {
        return;
    }

    libraryMetaDataTimer->stop();
    MusicList::iterator music =
        musicList.findMusicByMusicId(libraryMetaDataMusicId);
    if (applyMetadata && music != musicList.end()) {
        qint64 duration = libraryMetaDataPlayer->duration();
        if (duration <= 0) {
            duration = libraryMetaDataPlayer
                ->metaData(QMediaMetaData::Duration).toLongLong();
        }
        music->applyMetadata(
            metadataText(libraryMetaDataPlayer->metaData(QMediaMetaData::Title)),
            metadataText(libraryMetaDataPlayer->metaData(QMediaMetaData::Author)),
            metadataText(libraryMetaDataPlayer->metaData(QMediaMetaData::AlbumTitle)),
            duration);
        libraryMetaDataChanged = true;
        saveMusic(*music, true);
    }

    libraryMetaDataMusicId.clear();
    QTimer::singleShot(0, this, &MusicWindow::startNextLibraryMetaData);
}

bool MusicWindow::libraryMetaDataMatchesCurrentTrack() const
{
    if (libraryMetaDataMusicId.isEmpty()) {
        return false;
    }
    const MusicList &library = musicList;
    const MusicList::const_iterator music =
        library.findMusicByMusicId(libraryMetaDataMusicId);
    return music != library.end()
        && libraryMetaDataPlayer->currentMedia().request().url()
            == music->getMusicUrl();
}

void MusicWindow::onLibraryMetaDataAvailableChanged(bool available)
{
    if (available && libraryMetaDataPlayer->isMetaDataAvailable()
        && libraryMetaDataMatchesCurrentTrack()) {
        finishLibraryMetaData(true);
    }
}

void MusicWindow::onLibraryMediaStatusChanged(QMediaPlayer::MediaStatus status)
{
    if (!libraryMetaDataMatchesCurrentTrack()) {
        return;
    }
    if (status == QMediaPlayer::LoadedMedia) {
        finishLibraryMetaData(true);
    } else if (status == QMediaPlayer::InvalidMedia) {
        finishLibraryMetaData(false);
    }
}

void MusicWindow::onLibraryMetaDataTimeout()
{
    finishLibraryMetaData(libraryMetaDataPlayer->isMetaDataAvailable()
                          && libraryMetaDataMatchesCurrentTrack());
}
