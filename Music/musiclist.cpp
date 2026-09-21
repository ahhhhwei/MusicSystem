#include "musiclist.h"

#include <QDir>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QSqlError>
#include <QSqlQuery>
#include <QDebug>

namespace {

bool isSupportedAudioFile(const QFileInfo &fileInfo)
{
    static const QSet<QString> supportedSuffixes = {
        "mp3", "flac", "wav", "m4a", "aac", "ogg", "wma"
    };

    QMimeDatabase mimeDatabase;
    const QString mimeName = mimeDatabase.mimeTypeForFile(
        fileInfo, QMimeDatabase::MatchContent).name();
    if (mimeName.startsWith("audio/")) {
        return true;
    }

    const bool mimeIsGeneric = mimeName.isEmpty()
        || mimeName == "application/octet-stream"
        || mimeName == "application/x-octet-stream";
    return mimeIsGeneric
        && supportedSuffixes.contains(fileInfo.suffix().toLower());
}

bool setDatabaseError(QString *errorMessage, const QString &message)
{
    if (errorMessage) {
        *errorMessage = message;
    }
    return false;
}

} // namespace

QStringList MusicList::addMusicsByUrl(const QList<QUrl> &musicUrls)
{
    QStringList addedMusicIds;

    for (const QUrl &url : musicUrls) {
        if (!url.isLocalFile()) {
            continue;
        }

        QFileInfo fileInfo(url.toLocalFile());
        if (!fileInfo.exists() || !fileInfo.isFile() || !isSupportedAudioFile(fileInfo)) {
            continue;
        }

        QString absolutePath = fileInfo.canonicalFilePath();
        if (absolutePath.isEmpty()) {
            absolutePath = fileInfo.absoluteFilePath();
        }

        const QString pathKey = normalizedPathKey(absolutePath);
        if (musicPaths.contains(pathKey)) {
            continue;
        }

        Music music(QUrl::fromLocalFile(absolutePath));
        musicPaths.insert(pathKey);
        addedMusicIds.append(music.getMusicId());
        musicList.push_back(music);
        musicIndexById.insert(music.getMusicId(), musicList.size() - 1);
    }

    return addedMusicIds;
}

MusicList::iterator MusicList::findMusicByMusicId(const QString &musicId)
{
    const auto index = musicIndexById.constFind(musicId);
    if (index == musicIndexById.cend()
        || index.value() < 0 || index.value() >= musicList.size()) {
        return end();
    }
    return musicList.begin() + index.value();
}

MusicList::const_iterator MusicList::findMusicByMusicId(const QString &musicId) const
{
    const auto index = musicIndexById.constFind(musicId);
    if (index == musicIndexById.cend()
        || index.value() < 0 || index.value() >= musicList.size()) {
        return end();
    }
    return musicList.cbegin() + index.value();
}

MusicList::iterator MusicList::begin() { return musicList.begin(); }
MusicList::iterator MusicList::end() { return musicList.end(); }
MusicList::const_iterator MusicList::begin() const { return musicList.cbegin(); }
MusicList::const_iterator MusicList::end() const { return musicList.cend(); }
int MusicList::size() const { return musicList.size(); }
bool MusicList::isEmpty() const { return musicList.isEmpty(); }

bool MusicList::initializeDatabase(QSqlDatabase database, QString *errorMessage)
{
    if (!database.isValid() || !database.isOpen()) {
        return setDatabaseError(errorMessage, QStringLiteral("数据库连接不可用。"));
    }

    QSqlQuery query(database);
    const QString createTable =
        "CREATE TABLE IF NOT EXISTS MusicInfo("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "musicId TEXT NOT NULL, "
        "musicName TEXT, "
        "musicSinger TEXT, "
        "albumName TEXT, "
        "musicUrl TEXT NOT NULL, "
        "duration INTEGER DEFAULT 0, "
        "isLike INTEGER DEFAULT 0, "
        "isHistory INTEGER DEFAULT 0, "
        "addedAt INTEGER DEFAULT 0, "
        "lastPlayedAt INTEGER DEFAULT 0)";
    if (!query.exec(createTable)) {
        return setDatabaseError(errorMessage, query.lastError().text());
    }

    if (!database.transaction()) {
        return setDatabaseError(errorMessage, database.lastError().text());
    }

    auto failTransaction = [&database, errorMessage](const QString &message) {
        database.rollback();
        return setDatabaseError(errorMessage, message);
    };
    auto ensureColumn = [&database, &failTransaction](
                            const QString &name,
                            const QString &definition) {
        QSqlQuery info(database);
        if (!info.exec("PRAGMA table_info(MusicInfo)")) {
            return failTransaction(info.lastError().text());
        }
        while (info.next()) {
            if (info.value(1).toString().compare(name, Qt::CaseInsensitive) == 0) {
                return true;
            }
        }
        QSqlQuery alter(database);
        if (!alter.exec("ALTER TABLE MusicInfo ADD COLUMN " + definition)) {
            return failTransaction(alter.lastError().text());
        }
        return true;
    };

    if (!ensureColumn("addedAt", "addedAt INTEGER DEFAULT 0")
        || !ensureColumn("lastPlayedAt", "lastPlayedAt INTEGER DEFAULT 0")) {
        return false;
    }

    const QStringList migrationStatements = {
        "DELETE FROM MusicInfo WHERE musicUrl IS NULL OR TRIM(musicUrl) = '' "
        "OR musicId IS NULL OR TRIM(musicId) = ''",
        "DELETE FROM MusicInfo WHERE musicUrl IS NOT NULL AND id NOT IN "
        "(SELECT MIN(id) FROM MusicInfo GROUP BY musicUrl)",
        "DELETE FROM MusicInfo WHERE musicId IS NOT NULL AND id NOT IN "
        "(SELECT MIN(id) FROM MusicInfo GROUP BY musicId)",
        "CREATE UNIQUE INDEX IF NOT EXISTS idx_MusicInfo_musicUrl "
        "ON MusicInfo(musicUrl)",
        "CREATE UNIQUE INDEX IF NOT EXISTS idx_MusicInfo_musicId "
        "ON MusicInfo(musicId)"
    };
    for (const QString &statement : migrationStatements) {
        if (!query.exec(statement)) {
            return failTransaction(query.lastError().text());
        }
    }

    if (!database.commit()) {
        return failTransaction(database.lastError().text());
    }
    if (errorMessage) {
        errorMessage->clear();
    }
    return true;
}

bool MusicList::readFromDB(const QSqlDatabase &database)
{
    musicList.clear();
    musicPaths.clear();
    musicIndexById.clear();

    if (!database.isValid() || !database.isOpen()) {
        return false;
    }

    QSqlQuery query(database);
    query.prepare(
        "SELECT musicId, musicName, musicSinger, albumName, musicUrl, "
        "duration, isLike, isHistory, addedAt, lastPlayedAt "
        "FROM MusicInfo ORDER BY addedAt ASC, id ASC");
    if (!query.exec()) {
        qWarning() << "读取音乐库失败:" << query.lastError().text();
        return false;
    }

    while (query.next()) {
        QFileInfo fileInfo(query.value(4).toString());
        if (!fileInfo.exists() || !fileInfo.isFile()) {
            continue;
        }

        QString absolutePath = fileInfo.canonicalFilePath();
        if (absolutePath.isEmpty()) {
            absolutePath = fileInfo.absoluteFilePath();
        }
        const QString pathKey = normalizedPathKey(absolutePath);
        if (musicPaths.contains(pathKey)) {
            continue;
        }

        Music music;
        music.setMusicId(query.value(0).toString());
        music.setMusicName(query.value(1).toString());
        music.setMusicSinger(query.value(2).toString());
        music.setMusicAlbum(query.value(3).toString());
        music.setMusicUrl(QUrl::fromLocalFile(absolutePath));
        music.setMusicDuration(query.value(5).toLongLong());
        music.setIsLike(query.value(6).toBool());
        music.setIsHistory(query.value(7).toBool());
        music.setAddedAt(query.value(8).toLongLong());
        music.setLastPlayedAt(query.value(9).toLongLong());

        musicList.push_back(music);
        musicPaths.insert(pathKey);
        musicIndexById.insert(music.getMusicId(), musicList.size() - 1);
    }

    return true;
}

bool MusicList::writeToDB(QSqlDatabase database) const
{
    if (!database.isValid() || !database.isOpen()) {
        return false;
    }

    if (!database.transaction()) {
        qWarning() << "无法开始数据库事务:" << database.lastError().text();
        return false;
    }

    for (const Music &music : musicList) {
        if (!music.saveToDatabase(database)) {
            database.rollback();
            return false;
        }
    }

    if (!database.commit()) {
        qWarning() << "提交音乐库失败:" << database.lastError().text();
        database.rollback();
        return false;
    }
    return true;
}

QString MusicList::normalizedPathKey(const QString &filePath)
{
    QString key = QDir::cleanPath(QDir::fromNativeSeparators(filePath));
#ifdef Q_OS_WIN
    key = key.toCaseFolded();
#endif
    return key;
}
