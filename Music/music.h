#ifndef MUSIC_H
#define MUSIC_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui { class Music; }
QT_END_NAMESPACE

class Music : public QWidget
{
    Q_OBJECT

public:
    Music(QWidget *parent = nullptr);
    ~Music();

private:
    Ui::Music *ui;
};
#endif // MUSIC_H
