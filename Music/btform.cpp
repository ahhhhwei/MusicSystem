#include "btform.h"
#include "ui_btform.h"

BtForm::BtForm(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::BtForm)
{
    ui->setupUi(this);
}

BtForm::~BtForm()
{
    delete ui;
}

void BtForm::setIconAndText(const QString &btIcon, const QString &btText,int pageId)
{
    ui->btIcon->setPixmap(QPixmap(btIcon));

    ui->btText->setText(btText);

    this->pageId = pageId;
}

void BtForm::mousePressEvent(QMouseEvent *Event)
{
    // 1.按钮按下后，修改其背景颜色
    ui->btStyle->setStyleSheet("#btStyle{background-color:rgb(30, 206, 154);}");
    // 2.按钮按下后，切换 bodyRight 中的 Page 页面

    emit btClick(pageId);
}
