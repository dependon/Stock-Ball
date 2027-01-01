#pragma once

#include <QWidget>
#include <QVector>
#include "stockservice.h"

class QLabel;
class QTimer;
class QVBoxLayout;

// 桌面浮动球（v3 设计）：渐变玻璃球 + 来源标签 + 悬停迷你持仓浮层 + 美化右键菜单。
// 直接订阅 StockService 行情，主窗口最小化到托盘时也能持续刷新。
class FloatBall : public QWidget {
    Q_OBJECT
public:
    explicit FloatBall(QWidget *parent = nullptr);
    void refreshFromCache();

signals:
    void openMainRequested();
    void hideRequested();
    void quitRequested();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;

private:
    void onQuotes(const QList<Quote> &quotes);
    void showHoverPopup();
    void hideHoverPopup();

    double m_pct = 0;
    bool m_valid = false;
    bool m_isIndex = true;   // true 显示指数配色/“上证”，false 持仓
    QString m_label = "上证";
    QVector<QPair<QString, double>> m_topList; // 悬停浮层用：名称、今日涨跌%

    bool m_hover = false;
    bool m_pressed = false;
    bool m_moved = false;
    QPoint m_pressPos;

    QWidget *m_popup = nullptr;
    QVBoxLayout *m_popupLay = nullptr;
    QTimer *m_showTimer = nullptr;
    QTimer *m_hideTimer = nullptr;
};
