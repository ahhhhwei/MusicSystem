#ifndef LRCPAGE_H
#define LRCPAGE_H

#include <QPropertyAnimation>
#include <QVector>
#include <QWidget>

struct LrcWordLine
{
    LrcWordLine(qint64 time = 0, const QString &text = QString())
        : lrcTime(time)
        , lrcText(text)
    {
    }

    qint64 lrcTime;
    QString lrcText;
};

namespace Ui {
class LrcPage;
}

class LrcPage : public QWidget
{
    Q_OBJECT

public:
    explicit LrcPage(QWidget *parent = nullptr);
    ~LrcPage();

    bool parseLrcFile(const QString &lrcFilePath);
    void setTrackInfo(const QString &musicName, const QString &musicSinger);
    void showLrcWordLine(qint64 time);
    int getLrcWordLineIndex(qint64 time) const;
    QString getLrcWordByIndex(int index) const;

private:
    void clearLyricLines(const QString &message);

    Ui::LrcPage *ui;
    QPropertyAnimation *animation;
    QVector<LrcWordLine> lrcWordLines;
};

#endif // LRCPAGE_H
