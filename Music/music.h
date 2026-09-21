#ifndef MUSIC_H
#define MUSIC_H

#include <QSqlDatabase>
#include <QString>
#include <QUrl>

class Music
{
public:
    Music();
    explicit Music(const QUrl &url);

    void setMusicId(const QString &musicId);
    void setMusicName(const QString &musicName);
    void setMusicSinger(const QString &musicSinger);
    void setMusicAlbum(const QString &musicAlbum);
    void setMusicDuration(qint64 duration);
    void setIsLike(bool isLike);
    void setIsHistory(bool isHistory);
    void setMusicUrl(const QUrl &musicUrl);
    void setAddedAt(qint64 addedAt);
    void setLastPlayedAt(qint64 lastPlayedAt);

    QString getMusicName() const;
    QString getMusicSinger() const;
    QString getMusicAlbum() const;
    qint64 getMusicDuration() const;
    bool getIsLike() const;
    bool getIsHistory() const;
    QUrl getMusicUrl() const;
    QString getMusicId() const;
    qint64 getAddedAt() const;
    qint64 getLastPlayedAt() const;

    void applyMetadata(const QString &name,
                       const QString &singer,
                       const QString &album,
                       qint64 mediaDuration);
    QString getLrcFilePath() const;
    bool saveToDatabase(const QSqlDatabase &database) const;

private:
    void parseMediaMetaMusic();

    QString musicId;
    QString musicName;
    QString musicSinger;
    QString musicAlbum;
    qint64 duration;
    bool isLike;
    bool isHistory;
    QUrl musicUrl;
    qint64 addedAt;
    qint64 lastPlayedAt;
};

#endif // MUSIC_H
