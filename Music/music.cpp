#include "music.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QDebug>

Music::Music()
    : duration(0)
    , isLike(false)
    , isHistory(false)
    , addedAt(0)
    , lastPlayedAt(0)
{
}

Music::Music(const QUrl &url)
    : Music()
{
    musicUrl = url;
    musicId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    addedAt = QDateTime::currentMSecsSinceEpoch();
    parseMediaMetaMusic();
}

void Music::setMusicId(const QString &value) { musicId = value; }
void Music::setMusicName(const QString &value) { musicName = value; }
void Music::setMusicSinger(const QString &value) { musicSinger = value; }
void Music::setMusicAlbum(const QString &value) { musicAlbum = value; }
void Music::setMusicDuration(qint64 value) { duration = qMax<qint64>(0, value); }
void Music::setIsLike(bool value) { isLike = value; }
void Music::setIsHistory(bool value) { isHistory = value; }
void Music::setMusicUrl(const QUrl &value) { musicUrl = value; }
void Music::setAddedAt(qint64 value) { addedAt = value; }
void Music::setLastPlayedAt(qint64 value) { lastPlayedAt = value; }

QString Music::getMusicName() const { return musicName; }
QString Music::getMusicSinger() const { return musicSinger; }
QString Music::getMusicAlbum() const { return musicAlbum; }
qint64 Music::getMusicDuration() const { return duration; }
bool Music::getIsLike() const { return isLike; }
bool Music::getIsHistory() const { return isHistory; }
QUrl Music::getMusicUrl() const { return musicUrl; }
QString Music::getMusicId() const { return musicId; }
qint64 Music::getAddedAt() const { return addedAt; }
qint64 Music::getLastPlayedAt() const { return lastPlayedAt; }

void Music::applyMetadata(const QString &name,
                          const QString &singer,
                          const QString &album,
                          qint64 mediaDuration)
{
    if (!name.trimmed().isEmpty()) {
        musicName = name.trimmed();
    }
    if (!singer.trimmed().isEmpty()) {
        musicSinger = singer.trimmed();
    }
    if (!album.trimmed().isEmpty()) {
        musicAlbum = album.trimmed();
    }
    if (mediaDuration > 0) {
        duration = mediaDuration;
    }
}

QString Music::getLrcFilePath() const
{
    const QFileInfo audioFile(musicUrl.toLocalFile());
    return audioFile.dir().filePath(audioFile.completeBaseName() + ".lrc");
}

bool Music::saveToDatabase(const QSqlDatabase &database) const
{
    if (!database.isValid() || !database.isOpen()) {
        return false;
    }

    QSqlQuery query(database);
    query.prepare(
        "INSERT INTO MusicInfo("
        "musicId, musicName, musicSinger, albumName, musicUrl, duration, "
        "isLike, isHistory, addedAt, lastPlayedAt) "
        "VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(musicUrl) DO UPDATE SET "
        "musicName = excluded.musicName, "
        "musicSinger = excluded.musicSinger, "
        "albumName = excluded.albumName, "
        "duration = excluded.duration, "
        "isLike = excluded.isLike, "
        "isHistory = excluded.isHistory, "
        "addedAt = excluded.addedAt, "
        "lastPlayedAt = excluded.lastPlayedAt");
    query.addBindValue(musicId);
    query.addBindValue(musicName);
    query.addBindValue(musicSinger);
    query.addBindValue(musicAlbum);
    query.addBindValue(musicUrl.toLocalFile());
    query.addBindValue(duration);
    query.addBindValue(isLike ? 1 : 0);
    query.addBindValue(isHistory ? 1 : 0);
    query.addBindValue(addedAt);
    query.addBindValue(lastPlayedAt);

    if (!query.exec()) {
        qWarning() << "保存歌曲失败:" << query.lastError().text();
        return false;
    }
    return true;
}

void Music::parseMediaMetaMusic()
{
    const QFileInfo fileInfo(musicUrl.toLocalFile());
    const QString baseName = fileInfo.completeBaseName().trimmed();
    const int separator = baseName.lastIndexOf(" - ");

    if (musicName.isEmpty()) {
        musicName = separator >= 0 ? baseName.left(separator).trimmed() : baseName;
    }
    if (musicName.isEmpty()) {
        musicName = "未知歌曲";
    }

    if (musicSinger.isEmpty()) {
        musicSinger = separator >= 0
            ? baseName.mid(separator + 3).trimmed()
            : QStringLiteral("未知歌手");
    }
    if (musicSinger.isEmpty()) {
        musicSinger = "未知歌手";
    }
    if (musicAlbum.isEmpty()) {
        musicAlbum = "未知专辑";
    }
    duration = qMax<qint64>(0, duration);
}
