#pragma once

#include <QWidget>
#include "stockservice.h"

// 五档盘口：卖5~卖1 + 最新价条 + 买1~买5，带挂单深度背景条
class OrderBook : public QWidget {
    Q_OBJECT
public:
    explicit OrderBook(QWidget *parent = nullptr);
    void setQuote(const Quote &q);
    void clearQuote();
    QSize minimumSizeHint() const override { return QSize(240, 250); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    Quote m_q;
    bool m_valid = false;
};
