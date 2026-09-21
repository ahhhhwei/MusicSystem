#ifndef COMMONPAGE_H
#define COMMONPAGE_H

#include "musiclist.h"

#include <QStringList>
#include <QWidget>

namespace Ui {
class CommonPage;
}

enum PageType
{
    LIKE_PAGE,
    LOCAL_PAGE,
    HISTORY_PAGE
};

class CommonPage : public QWidget
{
    Q_OBJECT

public:
    explicit CommonPage(QWidget *parent = nullptr);
    ~CommonPage();

    void setMusicListType(PageType pageType);
    void configure(const QString &title);
    void setFilterText(const QString &filterText, MusicList &musicList);
    void refresh(MusicList &musicList);
    void setMusicImage(const QPixmap &pixmap);

    QString getMusicIdByIndex(int index) const;
    int indexOfMusicId(const QString &musicId) const;
    int musicCount() const;
    QStringList musicIds() const;

signals:
    void favoriteChanged(bool isFavorite, const QString &musicId);
    void playAll(PageType pageType);
    void playMusicByIndex(CommonPage *page, int index);

private:
    void rebuildTrackIds(MusicList &musicList);

    Ui::CommonPage *ui;
    PageType pageType;
    QStringList musicOfPage;
    QString filterText;
};

#endif // COMMONPAGE_H
