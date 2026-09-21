#include "artwork.h"

#include <QColor>
#include <QLinearGradient>
#include <QPainter>
#include <QPen>

namespace {

QPixmap renderMark(const QSize &requestedSize)
{
    const QSize size = requestedSize.expandedTo(QSize(32, 32));
    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF canvas(QPointF(0, 0), QSizeF(size));
    QLinearGradient background(canvas.topLeft(), canvas.bottomRight());
    background.setColorAt(0.0, QColor("#0F766E"));
    background.setColorAt(0.55, QColor("#14B8A6"));
    background.setColorAt(1.0, QColor("#2563EB"));
    painter.setPen(Qt::NoPen);
    painter.setBrush(background);
    const qreal radius = qMin(size.width(), size.height()) * 0.18;
    painter.drawRoundedRect(canvas.adjusted(1, 1, -1, -1), radius, radius);

    painter.setBrush(QColor(255, 255, 255, 28));
    painter.drawEllipse(QPointF(size.width() * 0.2, size.height() * 0.2),
                        size.width() * 0.23, size.height() * 0.23);
    painter.drawEllipse(QPointF(size.width() * 0.86, size.height() * 0.82),
                        size.width() * 0.36, size.height() * 0.36);

    const qreal unit = qMin(size.width(), size.height());
    QPen notePen(Qt::white, qMax<qreal>(2.0, unit * 0.065),
                 Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(notePen);
    painter.setBrush(Qt::white);
    const QPointF leftStem(size.width() * 0.43, size.height() * 0.30);
    const QPointF rightStem(size.width() * 0.70, size.height() * 0.23);
    painter.drawLine(leftStem, QPointF(leftStem.x(), size.height() * 0.68));
    painter.drawLine(rightStem, QPointF(rightStem.x(), size.height() * 0.60));
    painter.drawLine(leftStem, rightStem);
    painter.drawEllipse(QPointF(size.width() * 0.35, size.height() * 0.72),
                        unit * 0.12, unit * 0.09);
    painter.drawEllipse(QPointF(size.width() * 0.62, size.height() * 0.64),
                        unit * 0.12, unit * 0.09);

    return pixmap;
}

} // namespace

namespace Artwork {

QPixmap defaultCover(const QSize &size)
{
    return renderMark(size);
}

QIcon applicationIcon()
{
    QIcon icon;
    icon.addPixmap(renderMark(QSize(32, 32)));
    icon.addPixmap(renderMark(QSize(64, 64)));
    icon.addPixmap(renderMark(QSize(128, 128)));
    return icon;
}

} // namespace Artwork
