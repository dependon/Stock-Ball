#pragma once

#include <QWidget>
#include <QVector>

// 迷你走势线（Sparkline）：折线 + 渐变面积填充，自动按涨跌着色
class Sparkline : public QWidget {
    Q_OBJECT
public:
    explicit Sparkline(QWidget *parent = nullptr);
    void setValues(const QVector<double> &vals);
    QSize minimumSizeHint() const override { return QSize(80, 30); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<double> m_vals;
    void onTheme();
};
