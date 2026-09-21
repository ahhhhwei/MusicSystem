#ifndef ARTWORK_H
#define ARTWORK_H

#include <QIcon>
#include <QPixmap>
#include <QSize>

namespace Artwork {

QPixmap defaultCover(const QSize &size = QSize(320, 320));
QIcon applicationIcon();

} // namespace Artwork

#endif // ARTWORK_H
