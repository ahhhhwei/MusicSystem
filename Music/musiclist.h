#ifndef MUSICLIST_H
#define MUSICLIST_H

#include "music.h"

#include <QList>
#include <QHash>
#include <QSet>
#include <QSqlDatabase>
#include <QStringList>
#include <QUrl>
#include <QVector>

class MusicList
{
public:
    using iterator = QVector<Music>::iterator;
    using const_iterator = QVector<Music>::const_iterator;

    QStringList addMusicsByUrl(const QList<QUrl> &musicUrls);

    iterator findMusicByMusicId(const QString &musicId);
    const_iterator findMusicByMusicId(const QString &musicId) const;

    iterator begin();
    iterator end();
    const_iterator begin() const;
    const_iterator end() const;

    int size() const;
    bool isEmpty() const;

    static bool initializeDatabase(QSqlDatabase database,
                                   QString *errorMessage = nullptr);
    bool readFromDB(const QSqlDatabase &database);
    bool writeToDB(QSqlDatabase database) const;

private:
    static QString normalizedPathKey(const QString &filePath);

    QVector<Music> musicList;
    QSet<QString> musicPaths;
    QHash<QString, int> musicIndexById;
};

#endif // MUSICLIST_H
