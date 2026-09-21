#include "musicslider.h"
#include "ui_musicslider.h"

#include <QMouseEvent>
#include <QResizeEvent>
#include <QtGlobal>

MusicSlider::MusicSlider(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MusicSlider)
    , currentPos(0)
    , maxWidth(qMax(1, width()))
{
    ui->setupUi(this);
    maxWidth = qMax(1, width());
    moveSlider();
}

MusicSlider::~MusicSlider()
{
    delete ui;
}

void MusicSlider::setStep(float ratio)
{
    if (!qIsFinite(ratio)) {
        ratio = 0.0f;
    }
    ratio = qBound(0.0f, ratio, 1.0f);
    setCurrentPosition(qRound(maxWidth * ratio));
}

void MusicSlider::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        setCurrentPosition(event->pos().x());
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void MusicSlider::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton) {
        setCurrentPosition(event->pos().x());
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void MusicSlider::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        setCurrentPosition(event->pos().x());
        emit seekRequested(currentPos / static_cast<float>(maxWidth));
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void MusicSlider::resizeEvent(QResizeEvent *event)
{
    const float ratio = maxWidth > 0
        ? currentPos / static_cast<float>(maxWidth)
        : 0.0f;
    QWidget::resizeEvent(event);
    maxWidth = qMax(1, event->size().width());
    currentPos = qRound(maxWidth * ratio);
    const int trackY = qMax(0, (event->size().height() - ui->inLine->height()) / 2);
    ui->inLine->setGeometry(0, trackY, maxWidth, ui->inLine->height());
    moveSlider();
}

void MusicSlider::setCurrentPosition(int position)
{
    currentPos = qBound(0, position, maxWidth);
    moveSlider();
}

void MusicSlider::moveSlider()
{
    ui->outLine->setGeometry(0, ui->inLine->y(),
                             currentPos, ui->inLine->height());
}
