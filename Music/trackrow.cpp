#include "trackrow.h"
#include "ui_trackrow.h"

TrackRow::TrackRow(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::TrackRow),
    favorite(false)
{
    ui->setupUi(this);
    connect(ui->likeBtn, &QPushButton::clicked, this, &TrackRow::toggleFavorite);
    setStyleSheet("#TrackRow{background-color:transparent;border-bottom:1px solid #E2E8F0;}");
    setFavorite(false);
}

TrackRow::~TrackRow()
{
    delete ui;
}

void TrackRow::enterEvent(QEvent *event)
{
    setStyleSheet("#TrackRow{background-color:#F0FDFA;border-bottom:1px solid #CCFBF1;}");
    QWidget::enterEvent(event);
}

void TrackRow::leaveEvent(QEvent *event)
{
    setStyleSheet("#TrackRow{background-color:transparent;border-bottom:1px solid #E2E8F0;}");
    QWidget::leaveEvent(event);
}

void TrackRow::setMusicName(const QString &musicName)
{
    ui->musicNameLabel->setText(musicName);
}

void TrackRow::setMusicSinger(const QString &musicSinger)
{
    ui->musicSingerLabel->setText(musicSinger);
}

void TrackRow::setMusicAlbum(const QString &musicAlbum)
{
    ui->musicAlbumLabel->setText(musicAlbum);
}

void TrackRow::setFavorite(bool isFavorite)
{
    favorite = isFavorite;
    ui->likeBtn->setText(favorite ? QStringLiteral("♥") : QStringLiteral("♡"));
    ui->likeBtn->setToolTip(favorite ? QStringLiteral("取消收藏")
                                     : QStringLiteral("添加到收藏"));
    ui->likeBtn->setStyleSheet(QString(
        "#likeBtn{border:none;background:transparent;color:%1;"
        "font-size:19px;font-weight:600;}"
        "#likeBtn:hover{color:#14B8A6;}")
        .arg(favorite ? "#0F766E" : "#64748B"));
}

void TrackRow::toggleFavorite()
{
    favorite = !favorite;
    setFavorite(favorite);
    emit favoriteChanged(favorite);
}
