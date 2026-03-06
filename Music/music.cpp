#include "music.h"
#include "ui_music.h"
#include <QMouseEvent>
#include <QGraphicsDropShadowEffect>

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
    // 设置窗口背景透明
    setAttribute(Qt::WA_TranslucentBackground);
    // 给窗口设置阴影效果
    QGraphicsDropShadowEffect* shadowEffect = new QGraphicsDropShadowEffect(this);
    shadowEffect->setOffset(0, 0);
    shadowEffect->setColor("#000000");
    shadowEffect->setBlurRadius(10);
    setGraphicsEffect(shadowEffect);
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
