#include "navigationitem.h"
#include "ui_navigationitem.h"

#include <QLabel>
#include <QMouseEvent>

NavigationItem::NavigationItem(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::NavigationItem)
    , pageIdentifier(-1)
{
    ui->setupUi(this);
    ui->btStyle->setAttribute(Qt::WA_StyledBackground, true);
    ui->lineBox->hide();

    const QList<QLabel *> bars = {
        ui->line1, ui->line2, ui->line3, ui->line4
    };
    for (int index = 0; index < bars.size(); ++index) {
        QPropertyAnimation *animation =
            new QPropertyAnimation(bars.at(index), "geometry", this);
        animation->setDuration(1150 + index * 120);
        animation->setKeyValueAt(0, QRect(index * 7, 15, 2, 0));
        animation->setKeyValueAt(0.5, QRect(index * 7, 0, 2, 15));
        animation->setKeyValueAt(1, QRect(index * 7, 15, 2, 0));
        animation->setLoopCount(-1);
        animations.append(animation);
    }
}

NavigationItem::~NavigationItem()
{
    delete ui;
}

void NavigationItem::configure(const QString &text, int newPageId)
{
    ui->btText->setText(text);
    pageIdentifier = newPageId;
}

int NavigationItem::pageId() const
{
    return pageIdentifier;
}

void NavigationItem::setSelected(bool selected)
{
    ui->btStyle->setStyleSheet(selected
        ? "QWidget#btStyle{background-color:#0F766E;border-radius:8px;}"
        : "QWidget#btStyle{background-color:transparent;border-radius:8px;}"
          "QWidget#btStyle:hover{background-color:#CCFBF1;}");
    ui->btText->setStyleSheet(selected
        ? "color:#FFFFFF;font-weight:600;"
        : "color:#334155;font-weight:500;");
    if (selected) {
        ui->lineBox->show();
        for (QPropertyAnimation *animation : animations) {
            if (animation->state() != QAbstractAnimation::Running) {
                animation->start();
            }
        }
    } else {
        ui->lineBox->hide();
        for (QPropertyAnimation *animation : animations) {
            animation->stop();
        }
    }
}

void NavigationItem::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || pageIdentifier < 0) {
        QWidget::mousePressEvent(event);
        return;
    }
    setSelected(true);
    emit activated(pageIdentifier);
    event->accept();
}
