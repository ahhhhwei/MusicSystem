#include "lrcpage.h"
#include "musiclist.h"

#include <QFile>
#include <QDataStream>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

namespace {

bool writeMinimalWave(const QString &filePath)
{
    QByteArray header;
    QDataStream stream(&header, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream.writeRawData("RIFF", 4);
    stream << quint32(36);
    stream.writeRawData("WAVE", 4);
    stream.writeRawData("fmt ", 4);
    stream << quint32(16) << quint16(1) << quint16(1)
           << quint32(8000) << quint32(16000)
           << quint16(2) << quint16(16);
    stream.writeRawData("data", 4);
    stream << quint32(0);

    QFile file(filePath);
    return file.open(QIODevice::WriteOnly)
        && file.write(header) == header.size();
}

} // namespace

class CoreTests : public QObject
{
    Q_OBJECT

private slots:
    void parsesStandardLrcTimestamps();
    void filtersDuplicateLocalFiles();
    void persistsAndRestoresMusic();
    void migratesLegacyDatabase();
};

void CoreTests::parsesStandardLrcTimestamps()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    const QString lrcPath = directory.filePath("sample.lrc");
    QFile file(lrcPath);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[ar:tester]\n"
               "[00:01.25]first line\n"
               "[00:02.500][00:03.50]second line\n");
    file.close();

    LrcPage page;
    QVERIFY(page.parseLrcFile(lrcPath));
    QCOMPARE(page.getLrcWordLineIndex(1249), -1);
    QCOMPARE(page.getLrcWordByIndex(page.getLrcWordLineIndex(1250)),
             QString("first line"));
    QCOMPARE(page.getLrcWordByIndex(page.getLrcWordLineIndex(2600)),
             QString("second line"));
    QCOMPARE(page.getLrcWordByIndex(page.getLrcWordLineIndex(3600)),
             QString("second line"));

    QVERIFY(!page.parseLrcFile(directory.filePath("missing.lrc")));
    QCOMPARE(page.getLrcWordLineIndex(1000), -1);
}

void CoreTests::filtersDuplicateLocalFiles()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    const QString audioPath = directory.filePath("Demo Song - Demo Artist.wav");
    QVERIFY(writeMinimalWave(audioPath));

    MusicList musicList;
    const QUrl audioUrl = QUrl::fromLocalFile(audioPath);
    const QStringList firstAdd = musicList.addMusicsByUrl({audioUrl, audioUrl});
    QCOMPARE(firstAdd.size(), 1);
    QCOMPARE(musicList.size(), 1);
    QCOMPARE(musicList.begin()->getMusicName(), QString("Demo Song"));
    QCOMPARE(musicList.begin()->getMusicSinger(), QString("Demo Artist"));

    QCOMPARE(musicList.addMusicsByUrl({audioUrl}).size(), 0);
    QCOMPARE(musicList.size(), 1);

    const QString disguisedPath = directory.filePath("not-audio.mp3");
    QFile disguisedFile(disguisedPath);
    QVERIFY(disguisedFile.open(QIODevice::WriteOnly));
    disguisedFile.write("plain text");
    disguisedFile.close();
    QCOMPARE(musicList.addMusicsByUrl({QUrl::fromLocalFile(disguisedPath)}).size(), 0);
}

void CoreTests::persistsAndRestoresMusic()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    const QString audioPath = directory.filePath("Persistent Track.wav");
    QVERIFY(writeMinimalWave(audioPath));

    const QString connectionName = "MusicSystemTestsConnection";
    {
        QSqlDatabase database = QSqlDatabase::addDatabase("QSQLITE", connectionName);
        database.setDatabaseName(":memory:");
        QVERIFY2(database.open(), qPrintable(database.lastError().text()));

        QString schemaError;
        QVERIFY2(MusicList::initializeDatabase(database, &schemaError),
                 qPrintable(schemaError));

        MusicList source;
        QCOMPARE(source.addMusicsByUrl({QUrl::fromLocalFile(audioPath)}).size(), 1);
        source.begin()->setIsLike(true);
        source.begin()->setIsHistory(true);
        source.begin()->setLastPlayedAt(123456);
        QVERIFY(source.writeToDB(database));

        MusicList restored;
        QVERIFY(restored.readFromDB(database));
        QCOMPARE(restored.size(), 1);
        QVERIFY(restored.begin()->getIsLike());
        QVERIFY(restored.begin()->getIsHistory());
        QCOMPARE(restored.begin()->getLastPlayedAt(), qint64(123456));

        database.close();
    }
    QSqlDatabase::removeDatabase(connectionName);
}

void CoreTests::migratesLegacyDatabase()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString audioPath = directory.filePath("Legacy Track.wav");
    QVERIFY(writeMinimalWave(audioPath));

    const QString connectionName = "MusicSystemLegacyMigration";
    {
        QSqlDatabase database = QSqlDatabase::addDatabase("QSQLITE", connectionName);
        database.setDatabaseName(directory.filePath("legacy.db"));
        QVERIFY2(database.open(), qPrintable(database.lastError().text()));

        QSqlQuery query(database);
        QVERIFY(query.exec(
            "CREATE TABLE MusicInfo("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, musicId TEXT, musicName TEXT, "
            "musicSinger TEXT, albumName TEXT, musicUrl TEXT, duration INTEGER, "
            "isLike INTEGER, isHistory INTEGER)"));
        query.prepare(
            "INSERT INTO MusicInfo(musicId, musicName, musicUrl) VALUES(?, ?, ?)");
        for (int index = 0; index < 2; ++index) {
            query.bindValue(0, "legacy-id");
            query.bindValue(1, "Legacy Track");
            query.bindValue(2, QUrl::fromLocalFile(audioPath).toLocalFile());
            QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
        }

        QString migrationError;
        QVERIFY2(MusicList::initializeDatabase(database, &migrationError),
                 qPrintable(migrationError));

        QVERIFY(query.exec("PRAGMA table_info(MusicInfo)"));
        QSet<QString> columns;
        while (query.next()) {
            columns.insert(query.value(1).toString());
        }
        QVERIFY(columns.contains("addedAt"));
        QVERIFY(columns.contains("lastPlayedAt"));

        QVERIFY(query.exec("SELECT COUNT(*) FROM MusicInfo"));
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toInt(), 1);

        Music replacement(QUrl::fromLocalFile(audioPath));
        replacement.setIsLike(true);
        QVERIFY(replacement.saveToDatabase(database));
        QVERIFY(replacement.saveToDatabase(database));

        MusicList restored;
        QVERIFY(restored.readFromDB(database));
        QCOMPARE(restored.size(), 1);
        QVERIFY(restored.begin()->getIsLike());
        database.close();
    }
    QSqlDatabase::removeDatabase(connectionName);
}

QTEST_MAIN(CoreTests)
#include "tst_core.moc"
