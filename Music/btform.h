#ifndef BTFORM_H
#define BTFORM_H

#include <QWidget>

namespace Ui {
class BtForm;
}

class BtForm : public QWidget
{
    Q_OBJECT

public:
    explicit BtForm(QWidget *parent = nullptr);
    ~BtForm();

    void setIconAndText(const QString& btIcon, const QString& btText, int pageId);

signals:
    void btClick(int id);

protected:
    void mousePressEvent(QMouseEvent* Event);
private:
    Ui::BtForm *ui;
    int pageId;
};

#endif // BTFORM_H
