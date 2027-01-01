#pragma once

#include <QMainWindow>
#include <QTimer>
#include <QMap>
#include <QStringList>
#include <QVector>
#include <QLabel>
#include "stockservice.h"
#include "indexcard.h"

class QTableWidget;
class QLineEdit;
class QSystemTrayIcon;
class QStackedWidget;
class QPushButton;
class FloatBall;
class LineChart;
class KLineChart;
class OrderBook;
class QHBoxLayout;
class QVBoxLayout;
class QFrame;
class AddHoldingDialog;

// 主界面（v3 方案B重构）：左侧导航 + 顶部栏 + 四个工作页 + 托盘 + 浮动球
// 页面：0 自选工作台  1 持仓组合  2 大盘行情  3 K线看盘
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void quitApp();
    void showBall();
    FloatBall *floatBall() const { return m_ball; }
    QStackedWidget *pages() const { return m_pages; }
    void selectPage(int idx);

protected:
    void closeEvent(QCloseEvent *) override;
    bool eventFilter(QObject *obj, QEvent *ev) override;

private:
    // 自绘标题栏（顶栏兼任）
    void toggleMaximize();
    void updateMaxBtn();
    int edgeAt(const QPoint &globalPos) const;
    void applyResize(const QPoint &globalPos);
    void setEdgeCursor(int edge);
    void clearEdgeCursor();

    // 构建 UI
    void buildSideBar(QHBoxLayout *root);
    void buildTopBar(QVBoxLayout *right);
    QWidget *buildBoardPage();
    QWidget *buildHoldPage();
    QWidget *buildMarketPage();
    QWidget *buildKlinePage();
    static QFrame *makeCard();

    // 数据与刷新
    void refresh();
    void fetchSparklines();
    void applyQuotes(const QList<Quote> &quotes);
    void handleMinute(const MinuteData &md);
    void rebuildWatchTable();
    void rebuildHoldTable();
    void updateBoardOverview();
    void updateKlineSide(const Quote &q);
    void loadKline(const QString &code, const QString &name);
    void loadKlineData();
    void openHoldingDialog(bool edit, const QString &code = QString());
    bool marketOpen() const;
    const Quote *quote(const QString &code) const;

    // 骨架
    QStackedWidget *m_pages = nullptr;
    QFrame *m_topBar = nullptr;
    QPushButton *m_btnMin = nullptr;
    QPushButton *m_btnMax = nullptr;
    QPushButton *m_btnClose = nullptr;
    bool m_dragging = false;
    QPoint m_dragOffset;
    bool m_resizing = false;
    int m_resizeEdge = 0;
    QPoint m_resizeStart;
    QRect m_startGeom;
    bool m_edgeCursor = false;
    QLabel *m_pageTitle = nullptr;
    QLabel *m_pageSub = nullptr;
    QLabel *m_mktPill = nullptr;
    QLabel *m_dbStatus = nullptr;
    QPushButton *m_themeBtn = nullptr;
    QVector<QPushButton *> m_navBtns;
    QVector<QLabel *> m_tabDots;

    // 自选工作台
    QVector<IndexCardWidget *> m_idxCards;
    QLineEdit *m_search = nullptr;
    QTableWidget *m_watchTable = nullptr;
    QLabel *m_watchCount = nullptr;
    int m_filter = 0; // 0全部 1沪A 2深A 3北交所
    QLabel *m_ovMv = nullptr;
    QLabel *m_ovToday = nullptr;
    QLabel *m_ovTotal = nullptr;
    LineChart *m_miniChart = nullptr;

    // 持仓组合
    QLabel *m_kpiMv = nullptr;
    QLabel *m_kpiCost = nullptr;
    QLabel *m_kpiPL = nullptr;
    QLabel *m_kpiToday = nullptr;
    QTableWidget *m_holdTable = nullptr;

    // 大盘行情
    QVector<LineChart *> m_marketCharts;

    // K线看盘
    QString m_klCode = "sh600519";
    QString m_klName = "贵州茅台";
    QString m_klPeriod = "day";
    QLineEdit *m_klCodeEdit = nullptr;
    QLabel *m_klNameLbl = nullptr;
    QLabel *m_klPriceLbl = nullptr;
    QStackedWidget *m_klStack = nullptr;
    KLineChart *m_klChart = nullptr;
    LineChart *m_klMinChart = nullptr;
    OrderBook *m_book = nullptr;
    QVector<QLabel *> m_kvVals;
    QVector<QPushButton *> m_segBtns;

    // 弹窗 / 托盘 / 浮动球
    AddHoldingDialog *m_holdDlg = nullptr;
    QSystemTrayIcon *m_tray = nullptr;
    FloatBall *m_ball = nullptr;

    QMap<QString, Quote> m_quotes;
    QMap<QString, QVector<double>> m_minutes;
    QMap<QString, QVector<double>> m_sparks;
    QStringList m_order;
    QTimer *m_timer = nullptr;
    QTimer *m_minuteTimer = nullptr;
    int m_tick = 0;
    bool m_reallyQuit = false;
};
