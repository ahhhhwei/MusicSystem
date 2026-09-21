#include "commonpage.h"
#include "ui_commonpage.h"

#include "artwork.h"
#include "trackrow.h"

#include <QListWidgetItem>
#include <algorithm>

CommonPage::CommonPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::CommonPage)
    , pageType(LOCAL_PAGE)
{
    ui->setupUi(this);
    ui->pageMusicList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    connect(ui->playAllBtn, &QPushButton::clicked, this, [this]() {
        emit playAll(pageType);
    });
    connect(ui->pageMusicList, &QListWidget::doubleClicked, this,
            [this](const QModelIndex &index) {
                emit playMusicByIndex(this, index.row());
            });
}

CommonPage::~CommonPage()
{
    delete ui;
}

void CommonPage::setMusicListType(PageType value)
{
    pageType = value;
}

void CommonPage::configure(const QString &title)
{
    ui->pageTitleLabel->setText(title);
    ui->musicImageLabel->setPixmap(Artwork::defaultCover(QSize(300, 300)));
    ui->musicImageLabel->setScaledContents(true);
}

void CommonPage::setFilterText(const QString &value, MusicList &musicList)
{
    filterText = value.trimmed();
    refresh(musicList);
}

void CommonPage::rebuildTrackIds(MusicList &musicList)
{
    musicOfPage.clear();

    QVector<QPair<qint64, QString>> historyMusic;
    for (const Music &music : musicList) {
        const bool matchesFilter = filterText.isEmpty()
            || music.getMusicName().contains(filterText, Qt::CaseInsensitive)
            || music.getMusicSinger().contains(filterText, Qt::CaseInsensitive)
            || music.getMusicAlbum().contains(filterText, Qt::CaseInsensitive);
        if (!matchesFilter) {
            continue;
        }

        if (pageType == LIKE_PAGE && music.getIsLike()) {
            musicOfPage.append(music.getMusicId());
        } else if (pageType == LOCAL_PAGE) {
            musicOfPage.append(music.getMusicId());
        } else if (pageType == HISTORY_PAGE && music.getIsHistory()) {
            historyMusic.append(qMakePair(music.getLastPlayedAt(), music.getMusicId()));
        }
    }

    if (pageType == HISTORY_PAGE) {
        std::sort(historyMusic.begin(), historyMusic.end(),
                  [](const QPair<qint64, QString> &left,
                     const QPair<qint64, QString> &right) {
                      return left.first > right.first;
                  });
        for (const auto &entry : historyMusic) {
            musicOfPage.append(entry.second);
        }
    }
}

void CommonPage::refresh(MusicList &musicList)
{
    ui->pageMusicList->clear();
    rebuildTrackIds(musicList);

    for (const QString &musicId : musicOfPage) {
        const MusicList::iterator music = musicList.findMusicByMusicId(musicId);
        if (music == musicList.end()) {
            continue;
        }

        TrackRow *trackRow = new TrackRow(ui->pageMusicList);
        trackRow->setMusicName(music->getMusicName());
        trackRow->setMusicSinger(music->getMusicSinger());
        trackRow->setMusicAlbum(music->getMusicAlbum());
        trackRow->setFavorite(music->getIsLike());

        QListWidgetItem *item = new QListWidgetItem(ui->pageMusicList);
        item->setSizeHint(QSize(trackRow->width(), trackRow->height()));
        ui->pageMusicList->setItemWidget(item, trackRow);

        connect(trackRow, &TrackRow::favoriteChanged, this,
                [this, musicId](bool isLike) {
                    emit favoriteChanged(isLike, musicId);
                });
    }
}

void CommonPage::setMusicImage(const QPixmap &pixmap)
{
    ui->musicImageLabel->setPixmap(
        pixmap.isNull() ? Artwork::defaultCover(QSize(300, 300)) : pixmap);
    ui->musicImageLabel->setScaledContents(true);
}

QString CommonPage::getMusicIdByIndex(int index) const
{
    if (index < 0 || index >= musicOfPage.size()) {
        return QString();
    }
    return musicOfPage.at(index);
}

int CommonPage::indexOfMusicId(const QString &musicId) const
{
    return musicOfPage.indexOf(musicId);
}

int CommonPage::musicCount() const
{
    return musicOfPage.size();
}

QStringList CommonPage::musicIds() const
{
    return musicOfPage;
}
