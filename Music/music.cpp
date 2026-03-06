#include "music.h"
#include "ui_music.h"
#include <QMouseEvent>

Music::Music(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Music)
{
    ui->setupUi(this);
    initUi();
}

Music::~Music()
{
    delete ui;
}

void Music::initUi()
{
    this->setWindowFlag(Qt::FramelessWindowHint);
}


void Music::on_quit_clicked()
{
    close();
}

void Music::mouseMoveEvent(QMouseEvent *event)
{
    if (Qt::LeftButton == event->buttons())
    {
        move(event->globalPos() - dragPosition);
        return;
    }
    // 其他事件交给父类处理
    QWidget::mouseMoveEvent(event);
}

void Music::mousePressEvent(QMouseEvent *event)
{
    if (Qt::LeftButton == event->button())
    {
        dragPosition = event->globalPos() - geometry().topLeft();
        return;
    }
    // 其他事件交给父类处理
    QWidget::mousePressEvent(event);
}
