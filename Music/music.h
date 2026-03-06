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

    void initUi();

private slots:
    void on_quit_clicked();

protected:
    void mouseMoveEvent(QMouseEvent *event);
    void mousePressEvent(QMouseEvent *event);


private:
    Ui::Music *ui;
    QPoint dragPosition;
};
#endif // MUSIC_H
