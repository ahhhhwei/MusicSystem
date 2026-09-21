#ifndef NAVIGATIONITEM_H
#define NAVIGATIONITEM_H

#include <QList>
#include <QPropertyAnimation>
#include <QWidget>

namespace Ui {
class NavigationItem;
}

class NavigationItem : public QWidget
{
    Q_OBJECT

public:
    explicit NavigationItem(QWidget *parent = nullptr);
    ~NavigationItem();

    void configure(const QString &text, int pageId);
    int pageId() const;
    void setSelected(bool selected);

signals:
    void activated(int pageId);

protected:
    void mousePressEvent(QMouseEvent *event) override;

private:
    Ui::NavigationItem *ui;
    int pageIdentifier;
    QList<QPropertyAnimation *> animations;
};

#endif // NAVIGATIONITEM_H
