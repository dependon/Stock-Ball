#pragma once

#include <QWidget>

// 今日区间条：直观显示现价处于当日最低~最高之间的位置
class RangeBar : public QWidget {
    Q_OBJECT
public:
    explicit RangeBar(QWidget *parent = nullptr);
    void setRange(double low, double high, double current);
    QSize minimumSizeHint() const override { return QSize(130, 38); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    double m_low = 0, m_high = 0, m_cur = 0;
};
