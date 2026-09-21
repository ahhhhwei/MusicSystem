#include "volumetool.h"
#include "ui_volumetool.h"

#include <QGraphicsDropShadowEffect>
#include <QMouseEvent>
#include <QPainter>
#include <QtGlobal>

VolumeTool::VolumeTool(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::VolumeTool)
    , isMuted(false)
    , volumeRatio(20)
{
    ui->setupUi(this);
    setWindowFlags(Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);

    QGraphicsDropShadowEffect *shadowEffect = new QGraphicsDropShadowEffect(this);
    shadowEffect->setColor("#646464");
    shadowEffect->setBlurRadius(10);
    shadowEffect->setOffset(0, 0);
    setGraphicsEffect(shadowEffect);

    ui->volumeRatio->setText("20%");
    updateMuteButton();

    const QRect track = ui->inLine->geometry();
    const int filledHeight = qRound(track.height() * 0.20);
    ui->outLine->setGeometry(ui->outLine->x(), track.bottom() - filledHeight + 1,
                             ui->outLine->width(), filledHeight);
    ui->sliderHandle->move(ui->sliderHandle->x(),
                           ui->outLine->y() - ui->sliderHandle->height() / 2);

    connect(ui->silenceBtn, &QPushButton::clicked,
            this, &VolumeTool::onSilenceBtnClicked);
    ui->volumeBox->installEventFilter(this);
}

VolumeTool::~VolumeTool()
{
    delete ui;
}

void VolumeTool::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);
    QPainter painter(this);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);

    const int center = width() / 2;
    const int bottom = height() - 1;
    QPolygon polygon;
    polygon << QPoint(center - 20, bottom - 20)
            << QPoint(center + 20, bottom - 20)
            << QPoint(center, bottom);
    painter.drawPolygon(polygon);
}

bool VolumeTool::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == ui->volumeBox) {
        if (event->type() == QEvent::MouseButtonPress) {
            QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                calcVolume(mouseEvent->pos().y());
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->buttons() & Qt::LeftButton) {
                calcVolume(mouseEvent->pos().y());
                emit setMusicVolume(volumeRatio);
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            QMouseEvent *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                calcVolume(mouseEvent->pos().y());
                emit setMusicVolume(volumeRatio);
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void VolumeTool::calcVolume(int mouseY)
{
    const QRect track = ui->inLine->geometry();
    const int top = track.top();
    const int bottom = track.bottom() + 1;
    const int position = qBound(top, mouseY, bottom);
    const int filledHeight = bottom - position;

    ui->outLine->setGeometry(ui->outLine->x(), position,
                             ui->outLine->width(), filledHeight);
    ui->sliderHandle->move(ui->sliderHandle->x(),
                           position - ui->sliderHandle->height() / 2);

    volumeRatio = qBound(0,
        qRound(filledHeight / static_cast<float>(qMax(1, track.height())) * 100),
        100);
    ui->volumeRatio->setText(QString::number(volumeRatio) + "%");
}

void VolumeTool::onSilenceBtnClicked()
{
    isMuted = !isMuted;
    updateMuteButton();
    emit setMusicMuted(isMuted);
}

void VolumeTool::updateMuteButton()
{
    ui->silenceBtn->setText(isMuted
        ? QStringLiteral("恢复声音")
        : QStringLiteral("静音"));
    ui->silenceBtn->setToolTip(isMuted
        ? QStringLiteral("恢复声音")
        : QStringLiteral("静音"));
}
