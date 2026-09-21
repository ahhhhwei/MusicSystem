#ifndef TRACKROW_H
#define TRACKROW_H

#include <QWidget>

namespace Ui {
class TrackRow;
}

class TrackRow : public QWidget
{
    Q_OBJECT

public:
    explicit TrackRow(QWidget *parent = nullptr);
    ~TrackRow();

    void enterEvent(QEvent *event) override;
    void leaveEvent(QEvent *event) override;

    void setMusicName(const QString &musicName);
    void setMusicSinger(const QString &musicSinger);
    void setMusicAlbum(const QString &musicAlbum);
    void setFavorite(bool favorite);

    void toggleFavorite();

signals:
    void favoriteChanged(bool favorite);

private:
    Ui::TrackRow *ui;
    bool favorite;
};

#endif // TRACKROW_H
