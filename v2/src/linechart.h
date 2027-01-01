#pragma once

#include <QWidget>
#include "stockservice.h"

// 分时走势小图（用于大盘指数卡片）
class LineChart : public QWidget {
    Q_OBJECT
public:
    explicit LineChart(QWidget *parent = nullptr);
    void setData(const MinuteData &md);
    QSize minimumSizeHint() const override { return QSize(160, 120); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    MinuteData m_data;
};
