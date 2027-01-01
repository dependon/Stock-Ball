#pragma once

#include <QWidget>
#include <QVector>
#include "stockservice.h"

// K 线图（蜡烛 + 均线 + 成交量 + 十字光标，滚轮缩放、拖动平移）
class KLineChart : public QWidget {
    Q_OBJECT
public:
    explicit KLineChart(QWidget *parent = nullptr);
    void setBars(const QVector<KBar> &bars);
    void resetView();

protected:
    void paintEvent(QPaintEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    QRect plotRect() const;
    int barCount() const { return m_bars.size(); }
    void clampStart();

    QVector<KBar> m_bars;
    QVector<double> m_ma5, m_ma10, m_ma20, m_ma30;
    int m_start = 0;        // 可见区间起始下标
    int m_count = 90;       // 可见根数
    int m_hover = -1;
    bool m_dragging = false;
    int m_dragStartX = 0;
    int m_dragStart = 0;
};
