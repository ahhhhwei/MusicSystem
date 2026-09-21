#include "lrcpage.h"
#include "ui_lrcpage.h"

#include <QFile>
#include <QRegularExpression>
#include <QTextCodec>
#include <algorithm>

LrcPage::LrcPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::LrcPage)
    , animation(new QPropertyAnimation(this, "geometry", this))
{
    ui->setupUi(this);
    setWindowFlag(Qt::FramelessWindowHint);

    animation->setDuration(350);
    animation->setStartValue(QRect(10, 10, width(), height()));
    animation->setEndValue(QRect(10, 10 + height(), width(), height()));

    connect(ui->hideBtn, &QPushButton::clicked, this, [this]() {
        animation->start();
    });
    connect(animation, &QPropertyAnimation::finished, this, &QWidget::hide);

    setTrackInfo(QString(), QString());
    showLrcWordLine(-1);
}

LrcPage::~LrcPage()
{
    delete ui;
}

bool LrcPage::parseLrcFile(const QString &lrcFilePath)
{
    lrcWordLines.clear();
    showLrcWordLine(-1);

    QFile file(lrcFilePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    const QByteArray data = file.readAll();
    QString content = QString::fromUtf8(data);
    if (content.contains(QChar::ReplacementCharacter)) {
        if (QTextCodec *codec = QTextCodec::codecForName("GB18030")) {
            content = codec->toUnicode(data);
        }
    }

    const QRegularExpression timeExpression(
        "\\[(\\d{1,3}):(\\d{1,2})(?:[\\.:](\\d{1,3}))?\\]");
    const QStringList lines = content.split(QRegularExpression("[\\r\\n]+"),
                                            Qt::SkipEmptyParts);

    for (const QString &line : lines) {
        QRegularExpressionMatchIterator matches = timeExpression.globalMatch(line);
        QVector<QRegularExpressionMatch> lineMatches;
        int lyricStart = -1;
        while (matches.hasNext()) {
            const QRegularExpressionMatch match = matches.next();
            lineMatches.append(match);
            lyricStart = qMax(lyricStart, match.capturedEnd());
        }
        if (lineMatches.isEmpty()) {
            continue;
        }

        const QString lyric = line.mid(lyricStart).trimmed();
        for (const QRegularExpressionMatch &match : lineMatches) {
            const qint64 minutes = match.captured(1).toLongLong();
            const qint64 seconds = match.captured(2).toLongLong();
            const QString fraction = match.captured(3);

            qint64 milliseconds = 0;
            if (fraction.size() == 1) {
                milliseconds = fraction.toLongLong() * 100;
            } else if (fraction.size() == 2) {
                milliseconds = fraction.toLongLong() * 10;
            } else if (fraction.size() >= 3) {
                milliseconds = fraction.left(3).toLongLong();
            }

            lrcWordLines.append(
                LrcWordLine((minutes * 60 + seconds) * 1000 + milliseconds,
                            lyric));
        }
    }

    std::stable_sort(lrcWordLines.begin(), lrcWordLines.end(),
                     [](const LrcWordLine &left, const LrcWordLine &right) {
                         return left.lrcTime < right.lrcTime;
                     });
    showLrcWordLine(-1);
    return !lrcWordLines.isEmpty();
}

void LrcPage::setTrackInfo(const QString &musicName, const QString &musicSinger)
{
    const QString title = musicName.trimmed();
    const QString artist = musicSinger.trimmed();
    ui->musicName->setText(title.isEmpty() ? QStringLiteral("未播放") : title);
    ui->musicSinger->setText(artist.isEmpty()
        ? QStringLiteral("请选择本地音乐")
        : artist);
}

void LrcPage::showLrcWordLine(qint64 time)
{
    const int index = getLrcWordLineIndex(time);
    if (index < 0) {
        clearLyricLines(QStringLiteral("当前歌曲暂无歌词"));
        return;
    }

    ui->line1->setText(getLrcWordByIndex(index - 3));
    ui->line2->setText(getLrcWordByIndex(index - 2));
    ui->line3->setText(getLrcWordByIndex(index - 1));
    ui->lineCenter->setText(getLrcWordByIndex(index));
    ui->line4->setText(getLrcWordByIndex(index + 1));
    ui->line5->setText(getLrcWordByIndex(index + 2));
    ui->line6->setText(getLrcWordByIndex(index + 3));
}

void LrcPage::clearLyricLines(const QString &message)
{
    ui->line1->clear();
    ui->line2->clear();
    ui->line3->clear();
    ui->lineCenter->setText(message);
    ui->line4->clear();
    ui->line5->clear();
    ui->line6->clear();
}

int LrcPage::getLrcWordLineIndex(qint64 time) const
{
    if (lrcWordLines.isEmpty() || time < 0) {
        return -1;
    }
    if (time < lrcWordLines.first().lrcTime) {
        return -1;
    }
    if (time == lrcWordLines.first().lrcTime) {
        return 0;
    }

    for (int index = 1; index < lrcWordLines.size(); ++index) {
        if (time < lrcWordLines.at(index).lrcTime) {
            return index - 1;
        }
    }
    return lrcWordLines.size() - 1;
}

QString LrcPage::getLrcWordByIndex(int index) const
{
    if (index < 0 || index >= lrcWordLines.size()) {
        return QString();
    }
    return lrcWordLines.at(index).lrcText;
}
