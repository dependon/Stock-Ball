#include "mainwindow.h"
#include "thememanager.h"
#include "stockdb.h"
#include "stockservice.h"
#include "linechart.h"
#include "sparkline.h"
#include "rangebar.h"
#include "orderbook.h"
#include "klinechart.h"
#include "floatball.h"
#include "addholdingdialog.h"
#include "format.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QStackedWidget>
#include <QFrame>
#include <QTableWidget>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QCloseEvent>
#include <QEvent>
#include <QMouseEvent>
#include <QDateTime>
#include <QSettings>
#include <QApplication>
#include <QScreen>
#include <QGuiApplication>

namespace {

QString pctText(double pct)
{
    return Format::pct(pct);
}

void colorItem(QTableWidgetItem *it, double v)
{
    auto *tm = ThemeManager::instance();
    it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    it->setForeground(v > 0 ? tm->up() : (v < 0 ? tm->down() : tm->muted()));
    QFont f = it->font();
    f.setBold(true);
    it->setFont(f);
}

QString volText(double shares)
{
    const double shou = shares / 100.0;
    if (shou >= 1e8)
        return QString::number(shou / 1e8, 'f', 2) + "亿手";
    if (shou >= 1e4)
        return QString::number(shou / 1e4, 'f', 2) + "万手";
    return QString::number(shou, 'f', 0) + "手";
}

QWidget *wrapCell(QWidget *inner)
{
    auto *w = new QWidget;
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(12, 4, 12, 4);
    l->setSpacing(0);
    l->addWidget(inner);
    return w;
}

QString amountText(double yuan)
{
    if (yuan >= 1e8)
        return QString::number(yuan / 1e8, 'f', 2) + "亿";
    if (yuan >= 1e4)
        return QString::number(yuan / 1e4, 'f', 2) + "万";
    return QString::number(yuan, 'f', 0);
}

} // namespace

QFrame *MainWindow::makeCard()
{
    auto *f = new QFrame;
    f->setProperty("card", true);
    return f;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("股票球 StockBall v3");
    // 自绘标题栏：去掉系统蓝条
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinimizeButtonHint);
    resize(1280, 840);
    qApp->installEventFilter(this);

    QSettings s("findfish", "StockBall2");
    ThemeManager::instance()->setTheme(s.value("theme", 0).toInt() == 1 ? ThemeManager::CloudWhite : ThemeManager::StarNight);
    ThemeManager::instance()->applyToApp();
    m_startGeom = s.value("main/geometry").toRect();
    if (m_startGeom.width() > 400)
        setGeometry(m_startGeom);

    auto *central = new QWidget(this);
    central->setObjectName("centralRoot");
    setCentralWidget(central);
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    buildSideBar(root);

    auto *right = new QWidget(central);
    auto *rl = new QVBoxLayout(right);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->setSpacing(0);
    buildTopBar(rl);

    m_pages = new QStackedWidget(right);
    m_pages->addWidget(buildBoardPage());   // 0
    m_pages->addWidget(buildHoldPage());    // 1
    m_pages->addWidget(buildMarketPage());  // 2
    m_pages->addWidget(buildKlinePage());   // 3
    rl->addWidget(m_pages, 1);
    root->addWidget(right, 1);

    m_tray = new QSystemTrayIcon(QIcon(":/res/stock.png"), this);
    m_tray->setToolTip("股票球 v3");
    auto *trayMenu = new QMenu(this);
    trayMenu->addAction("显示/隐藏主界面", this, [this] { setVisible(!isVisible()); });
    trayMenu->addAction("显示小球", this, &MainWindow::showBall);
    trayMenu->addSeparator();
    trayMenu->addAction("退出", this, &MainWindow::quitApp);
    m_tray->setContextMenu(trayMenu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger)
            setVisible(!isVisible());
    });
    m_tray->show();

    m_ball = new FloatBall(nullptr);
    QPoint ballPos = s.value("ball/pos").toPoint();
    if (ballPos.isNull()) {
        const QRect av = QGuiApplication::primaryScreen()->availableGeometry();
        ballPos = QPoint(av.right() - 140, av.top() + 70);
    }
    m_ball->move(ballPos);
    m_ball->show();
    connect(m_ball, &FloatBall::openMainRequested, this, [this] { show(); raise(); activateWindow(); });
    connect(m_ball, &FloatBall::hideRequested, m_ball, &FloatBall::hide);
    connect(m_ball, &FloatBall::quitRequested, this, &MainWindow::quitApp);

    connect(StockService::instance(), &StockService::quotesUpdated, this, &MainWindow::applyQuotes);
    connect(StockService::instance(), &StockService::minuteUpdated, this, &MainWindow::handleMinute);
    connect(StockService::instance(), &StockService::sparklineUpdated, this,
            [this](const QString &code, const QVector<double> &closes) {
        m_sparks.insert(code, closes);
        rebuildWatchTable();
    });
    connect(StockService::instance(), &StockService::klineUpdated, this,
            [this](const QString &code, const QString &period, const QVector<KBar> &bars) {
        if (code == m_klCode && period == m_klPeriod)
            m_klChart->setBars(bars);
    });
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        rebuildWatchTable();
        rebuildHoldTable();
        updateBoardOverview();
        const Quote *q = quote(m_klCode);
        if (q && q->valid)
            updateKlineSide(*q);
        m_themeBtn->setText(ThemeManager::instance()->isDark() ? "切换浅色「云白」" : "切换深色「星夜」");
    });

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::refresh);
    m_timer->start(5000);

    m_minuteTimer = new QTimer(this);
    connect(m_minuteTimer, &QTimer::timeout, this, [this] {
        for (const QString &c : QStringList{"sh000001", "sz399001", "sz399006"})
            StockService::instance()->fetchMinute(c);
        if (m_pages->currentIndex() == 3 && m_klPeriod == "min")
            StockService::instance()->fetchMinute(m_klCode);
        if (m_pages->currentIndex() == 3 && m_klPeriod != "min")
            loadKlineData();
    });
    m_minuteTimer->start(30000);

    m_order = StockDB::instance().watchlist();
    selectPage(0);
    if (s.value("main/maximized", false).toBool())
        showMaximized();
    refresh();
    for (const QString &c : QStringList{"sh000001", "sz399001", "sz399006"})
        StockService::instance()->fetchMinute(c);
    fetchSparklines();
    loadKlineData();
}

MainWindow::~MainWindow()
{
    if (m_ball)
        m_ball->deleteLater();
}

void MainWindow::buildSideBar(QHBoxLayout *root)
{
    auto *side = new QFrame(this);
    side->setObjectName("sideBar");
    side->setFixedWidth(206);
    auto *lay = new QVBoxLayout(side);
    lay->setContentsMargins(16, 22, 16, 18);
    lay->setSpacing(6);

    auto *brandRow = new QHBoxLayout;
    auto *logo = new QLabel("股", side);
    logo->setAlignment(Qt::AlignCenter);
    logo->setFixedSize(38, 38);
    logo->setStyleSheet("background:qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #5B8CFF, stop:1 #8B5CF6);"
                        "color:#ffffff; font-size:18px; font-weight:700; border-radius:11px;");
    auto *bCol = new QVBoxLayout;
    bCol->setSpacing(1);
    auto *bName = new QLabel("股票球", side);
    bName->setStyleSheet("font-size:16px; font-weight:700;");
    auto *bSub = new QLabel("StockBall v3", side);
    bSub->setProperty("faint", true);
    bSub->setStyleSheet("font-size:11px;");
    bCol->addWidget(bName);
    bCol->addWidget(bSub);
    brandRow->addWidget(logo);
    brandRow->addLayout(bCol);
    brandRow->addStretch();
    lay->addLayout(brandRow);

    auto *navCap = new QLabel("工作台", side);
    navCap->setProperty("faint", true);
    navCap->setStyleSheet("font-size:11px; margin-top:12px; margin-left:6px;");
    lay->addWidget(navCap);

    const QStringList navs = {"▦  自选工作台", "◈  持仓组合", "∿  大盘行情", "▤  K 线看盘"};
    for (int i = 0; i < navs.size(); ++i) {
        auto *b = new QPushButton(navs[i], side);
        b->setProperty("nav", true);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, i] { selectPage(i); });
        lay->addWidget(b);
        m_navBtns << b;
    }

    lay->addStretch();

    m_themeBtn = new QPushButton(side);
    m_themeBtn->setProperty("primary", true);
    m_themeBtn->setCursor(Qt::PointingHandCursor);
    m_themeBtn->setText(ThemeManager::instance()->isDark() ? "切换浅色「云白」" : "切换深色「星夜」");
    connect(m_themeBtn, &QPushButton::clicked, this, [this] {
        auto *tm = ThemeManager::instance();
        tm->setTheme(tm->isDark() ? ThemeManager::CloudWhite : ThemeManager::StarNight);
        QSettings("findfish", "StockBall2").setValue("theme", tm->isDark() ? 0 : 1);
    });
    lay->addWidget(m_themeBtn);

    auto *srcBox = new QFrame(side);
    srcBox->setProperty("subBox", true);
    auto *sl = new QVBoxLayout(srcBox);
    sl->setContentsMargins(12, 10, 12, 10);
    sl->setSpacing(4);
    auto *s1 = new QLabel("● 新浪实时  在线", srcBox);
    auto *s2 = new QLabel("● 腾讯 K线  在线", srcBox);
    for (auto *s : {s1, s2}) {
        s->setStyleSheet("color:#1FC98B; font-size:11px;");
        sl->addWidget(s);
    }
    m_dbStatus = new QLabel("状态: 就绪", srcBox);
    m_dbStatus->setProperty("faint", true);
    m_dbStatus->setStyleSheet("font-size:10.5px;");
    sl->addWidget(m_dbStatus);
    lay->addWidget(srcBox);

    root->addWidget(side);
}

void MainWindow::buildTopBar(QVBoxLayout *right)
{
    m_topBar = new QFrame(this);
    m_topBar->setObjectName("topBar");
    m_topBar->setFixedHeight(74);
    auto *lay = new QHBoxLayout(m_topBar);
    lay->setContentsMargins(26, 12, 12, 12);
    lay->setSpacing(8);

    auto *col = new QVBoxLayout;
    col->setSpacing(2);
    m_pageTitle = new QLabel("自选工作台", m_topBar);
    m_pageTitle->setProperty("pageTitle", true);
    m_pageSub = new QLabel("自选股实时行情 · 一目了然的价格区间与涨跌分布", m_topBar);
    m_pageSub->setProperty("muted", true);
    m_pageSub->setStyleSheet("font-size:12px;");
    col->addWidget(m_pageTitle);
    col->addWidget(m_pageSub);
    lay->addLayout(col);
    lay->addStretch();

    m_mktPill = new QLabel(m_topBar);
    lay->addWidget(m_mktPill);
    lay->addSpacing(14);

    // 自绘窗口控制按钮（无系统蓝条后的标题栏三件套）
    auto mkBtn = [&](const QString &txt) {
        auto *b = new QPushButton(txt, m_topBar);
        b->setProperty("winBtn", true);
        b->setFixedSize(42, 34);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    };
    m_btnMin = mkBtn("—");
    m_btnMax = mkBtn("□");
    m_btnClose = mkBtn("✕");
    m_btnClose->setProperty("closeBtn", true);
    connect(m_btnMin, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(m_btnMax, &QPushButton::clicked, this, &MainWindow::toggleMaximize);
    connect(m_btnClose, &QPushButton::clicked, this, [this] { close(); });
    updateMaxBtn();
    lay->addWidget(m_btnMin);
    lay->addWidget(m_btnMax);
    lay->addWidget(m_btnClose);

    right->addWidget(m_topBar);
}

void MainWindow::toggleMaximize()
{
    if (isMaximized())
        showNormal();
    else
        showMaximized();
    updateMaxBtn();
}

void MainWindow::updateMaxBtn()
{
    m_btnMax->setText(isMaximized() ? "❐" : "□");
    m_btnMax->setToolTip(isMaximized() ? "还原" : "最大化");
}

int MainWindow::edgeAt(const QPoint &g) const
{
    if (isMaximized())
        return 0;
    const QRect r = frameGeometry();
    const int m = 6;
    int e = 0;
    if (g.x() <= r.left() + m) e |= 1;
    if (g.x() >= r.right() - m) e |= 2;
    if (g.y() <= r.top() + m) e |= 4;
    if (g.y() >= r.bottom() - m) e |= 8;
    return e;
}

void MainWindow::setEdgeCursor(int edge)
{
    if (m_edgeCursor)
        clearEdgeCursor();
    Qt::CursorShape c = Qt::ArrowCursor;
    if (edge == 1 || edge == 2) c = Qt::SizeHorCursor;
    else if (edge == 4 || edge == 8) c = Qt::SizeVerCursor;
    else if (edge == 5 || edge == 10) c = Qt::SizeFDiagCursor;
    else if (edge == 6 || edge == 9) c = Qt::SizeBDiagCursor;
    else return;
    QApplication::setOverrideCursor(c);
    m_edgeCursor = true;
}

void MainWindow::clearEdgeCursor()
{
    if (m_edgeCursor) {
        QApplication::restoreOverrideCursor();
        m_edgeCursor = false;
    }
}

void MainWindow::applyResize(const QPoint &g)
{
    const QPoint d = g - m_resizeStart;
    QRect r = m_startGeom;
    const int minW = 980, minH = 640;
    if (m_resizeEdge & 1) { int nl = r.left() + d.x(); if (r.right() - nl >= minW) r.setLeft(nl); }
    if (m_resizeEdge & 2) { int nr = r.right() + d.x(); if (nr - r.left() >= minW) r.setRight(nr); }
    if (m_resizeEdge & 4) { int nt = r.top() + d.y(); if (r.bottom() - nt >= minH) r.setTop(nt); }
    if (m_resizeEdge & 8) { int nb = r.bottom() + d.y(); if (nb - r.top() >= minH) r.setBottom(nb); }
    setGeometry(r);
}

bool MainWindow::eventFilter(QObject *obj, QEvent *ev)
{
    // 1) 顶栏拖动 / 双击最大化（排除按钮区域）
    if (obj == m_topBar) {
        if (ev->type() == QEvent::MouseButtonPress) {
            auto *me = static_cast<QMouseEvent *>(ev);
            if (me->button() == Qt::LeftButton) {
                QWidget *cw = childAt(m_topBar->mapFromGlobal(me->globalPosition().toPoint()));
                if (!qobject_cast<QPushButton *>(cw) && !isMaximized()) {
                    m_dragging = true;
                    m_dragOffset = me->globalPosition().toPoint() - frameGeometry().topLeft();
                    return true;
                }
            }
        } else if (ev->type() == QEvent::MouseMove && m_dragging) {
            auto *me = static_cast<QMouseEvent *>(ev);
            move(me->globalPosition().toPoint() - m_dragOffset);
            return true;
        } else if (ev->type() == QEvent::MouseButtonRelease) {
            m_dragging = false;
        } else if (ev->type() == QEvent::MouseButtonDblClick) {
            toggleMaximize();
            return true;
        }
    }

    // 2) 窗口边缘拉伸
    switch (ev->type()) {
    case QEvent::MouseMove: {
        auto *me = static_cast<QMouseEvent *>(ev);
        const QPoint g = me->globalPosition().toPoint();
        if (m_resizing) {
            applyResize(g);
            return true;
        }
        auto *w = qobject_cast<QWidget *>(obj);
        if (w && w->window() == this && w->isActiveWindow()) {
            const int e = edgeAt(g);
            if (e) {
                setEdgeCursor(e);
                if (me->buttons() & Qt::LeftButton) {
                    m_resizing = true;
                    m_resizeEdge = e;
                    m_resizeStart = g;
                    m_startGeom = frameGeometry();
                    return true;
                }
            } else if (m_edgeCursor) {
                clearEdgeCursor();
            }
        }
        break;
    }
    case QEvent::MouseButtonRelease:
        if (m_resizing) {
            m_resizing = false;
            clearEdgeCursor();
            QSettings("findfish", "StockBall2").setValue("main/geometry", frameGeometry());
        }
        break;
    case QEvent::Leave:
        if (!m_resizing && m_edgeCursor)
            clearEdgeCursor();
        break;
    default:
        break;
    }
    return QMainWindow::eventFilter(obj, ev);
}

QWidget *MainWindow::buildBoardPage()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(24, 22, 24, 22);
    lay->setSpacing(16);

    auto *idxRow = new QHBoxLayout;
    idxRow->setSpacing(14);
    const QList<QPair<QString, QString>> idxs = {
        {"sh000001", "上证指数"}, {"sz399001", "深证成指"}, {"sz399006", "创业板指"}
    };
    for (const auto &p : idxs) {
        auto *c = new IndexCardWidget(p.first, p.second, page);
        m_idxCards << c;
        idxRow->addWidget(c);
    }
    lay->addLayout(idxRow);

    auto *body = new QHBoxLayout;
    body->setSpacing(16);

    auto *watchCard = makeCard();
    auto *wcLay = new QVBoxLayout(watchCard);
    wcLay->setContentsMargins(16, 14, 16, 14);
    wcLay->setSpacing(10);

    auto *wh = new QHBoxLayout;
    auto *wt = new QLabel("我的自选", watchCard);
    wt->setProperty("cardTitle", true);
    m_watchCount = new QLabel("0", watchCard);
    m_watchCount->setAlignment(Qt::AlignCenter);
    m_watchCount->setFixedSize(26, 20);
    m_watchCount->setStyleSheet("background:qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #5B8CFF, stop:1 #8B5CF6);"
                                "color:#fff; border-radius:10px; font-size:11px; font-weight:700;");
    wh->addWidget(wt);
    wh->addWidget(m_watchCount);
    wh->addStretch();
    const QStringList filters = {"全部", "沪A", "深A", "北交所"};
    QList<QPushButton *> chipBtns;
    for (int i = 0; i < filters.size(); ++i) {
        auto *b = new QPushButton(filters[i], watchCard);
        b->setProperty("chip", true);
        b->setCheckable(true);
        b->setChecked(i == 0);
        b->setCursor(Qt::PointingHandCursor);
        chipBtns << b;
        connect(b, &QPushButton::clicked, this, [this, b, chipBtns, i] {
            for (auto *o : chipBtns) o->setChecked(o == b);
            m_filter = i;
            rebuildWatchTable();
        });
        wh->addWidget(b);
    }
    wcLay->addLayout(wh);

    auto *addRow = new QHBoxLayout;
    m_search = new QLineEdit(watchCard);
    m_search->setPlaceholderText("输入代码添加自选，如 600519 / 000002 / bj920002");
    m_search->setClearButtonEnabled(true);
    auto *btnAdd = new QPushButton("添加自选", watchCard);
    btnAdd->setProperty("primary", true);
    addRow->addWidget(m_search, 1);
    addRow->addWidget(btnAdd);
    wcLay->addLayout(addRow);

    m_watchTable = new QTableWidget(watchCard);
    m_watchTable->setColumnCount(7);
    m_watchTable->setHorizontalHeaderLabels({"名称 / 代码", "最新价", "涨跌幅", "今日区间", "近期走势", "成交量", "成交额"});
    m_watchTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_watchTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_watchTable->verticalHeader()->hide();
    m_watchTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_watchTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_watchTable->setAlternatingRowColors(true);
    m_watchTable->setContextMenuPolicy(Qt::CustomContextMenu);
    wcLay->addWidget(m_watchTable, 1);

    auto doAdd = [this] {
        const QString code = StockService::guessCode(m_search->text());
        if (code.size() < 8)
            return;
        m_search->clear();
        StockDB::instance().addWatch(code);
        m_order = StockDB::instance().watchlist();
        rebuildWatchTable();
        StockService::instance()->fetchQuotes({code});
        StockService::instance()->fetchSparkline(code);
    };
    connect(m_search, &QLineEdit::returnPressed, this, doAdd);
    connect(btnAdd, &QPushButton::clicked, this, doAdd);

    connect(m_watchTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        auto *it = m_watchTable->item(row, 0);
        if (!it)
            return;
        const QString code = it->data(Qt::UserRole).toString();
        const Quote *q = quote(code);
        loadKline(code, q && q->valid ? q->name : code);
    });
    connect(m_watchTable, &QTableWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const int row = m_watchTable->rowAt(pos.y());
        if (row < 0)
            return;
        const QString code = m_watchTable->item(row, 0)->data(Qt::UserRole).toString();
        QMenu menu(this);
        menu.addAction("查看 K 线", this, [this, code] {
            const Quote *q = quote(code);
            loadKline(code, q && q->valid ? q->name : code);
        });
        menu.addAction("删除自选", this, [this, code] {
            StockDB::instance().removeWatch(code);
            m_order = StockDB::instance().watchlist();
            rebuildWatchTable();
            fetchSparklines();
        });
        menu.exec(m_watchTable->viewport()->mapToGlobal(pos));
    });
    body->addWidget(watchCard, 1);

    auto *rightCol = new QVBoxLayout;
    rightCol->setSpacing(16);
    auto *ovCard = makeCard();
    ovCard->setFixedWidth(310);
    auto *ovLay = new QVBoxLayout(ovCard);
    ovLay->setContentsMargins(18, 16, 18, 18);
    ovLay->setSpacing(8);
    auto *ovTitle = new QLabel("持仓今日概览", ovCard);
    ovTitle->setProperty("cardTitle", true);
    ovLay->addWidget(ovTitle);
    auto *ovSub = new QLabel("持仓总市值", ovCard);
    ovSub->setProperty("faint", true);
    ovLay->addWidget(ovSub);
    m_ovMv = new QLabel("¥0.00", ovCard);
    m_ovMv->setStyleSheet("font-size:26px; font-weight:700;");
    ovLay->addWidget(m_ovMv);
    m_ovToday = new QLabel("今日盈亏  --", ovCard);
    m_ovTotal = new QLabel("累计盈亏  --", ovCard);
    ovLay->addWidget(m_ovToday);
    ovLay->addWidget(m_ovTotal);
    auto *goHold = new QPushButton("查看持仓详情 →", ovCard);
    goHold->setCursor(Qt::PointingHandCursor);
    connect(goHold, &QPushButton::clicked, this, [this] { selectPage(1); });
    ovLay->addSpacing(4);
    ovLay->addWidget(goHold);
    rightCol->addWidget(ovCard);

    auto *minCard = makeCard();
    auto *mcLay = new QVBoxLayout(minCard);
    mcLay->setContentsMargins(14, 12, 14, 10);
    auto *mcTitle = new QLabel("上证指数 · 分时速览", minCard);
    mcTitle->setProperty("cardTitle", true);
    mcTitle->setStyleSheet("font-size:13px;");
    mcLay->addWidget(mcTitle);
    m_miniChart = new LineChart(minCard);
    m_miniChart->setMinimumHeight(190);
    mcLay->addWidget(m_miniChart, 1);
    rightCol->addWidget(minCard, 1);

    body->addLayout(rightCol);
    lay->addLayout(body, 1);
    return page;
}

QWidget *MainWindow::buildHoldPage()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(24, 22, 24, 22);
    lay->setSpacing(16);

    auto *kpiRow = new QHBoxLayout;
    kpiRow->setSpacing(14);
    auto makeKpi = [&](const QString &title, QLabel **valOut) {
        auto *f = makeCard();
        auto *l = new QVBoxLayout(f);
        l->setContentsMargins(18, 14, 18, 14);
        l->setSpacing(6);
        auto *t = new QLabel(title, f);
        t->setProperty("muted", true);
        t->setStyleSheet("font-size:12.5px;");
        *valOut = new QLabel("--", f);
        (*valOut)->setProperty("kpi", true);
        l->addWidget(t);
        l->addWidget(*valOut);
        kpiRow->addWidget(f);
    };
    makeKpi("持仓总市值", &m_kpiMv);
    makeKpi("持仓总成本", &m_kpiCost);
    makeKpi("累计浮动盈亏", &m_kpiPL);
    makeKpi("今日浮动盈亏", &m_kpiToday);
    lay->addLayout(kpiRow);

    auto *card = makeCard();
    auto *cl = new QVBoxLayout(card);
    cl->setContentsMargins(16, 14, 16, 14);
    auto *h = new QHBoxLayout;
    auto *t = new QLabel("持仓明细", card);
    t->setProperty("cardTitle", true);
    auto *btnAdd = new QPushButton("＋ 新增持仓", card);
    btnAdd->setProperty("primary", true);
    h->addWidget(t);
    h->addStretch();
    h->addWidget(btnAdd);
    cl->addLayout(h);

    m_holdTable = new QTableWidget(card);
    m_holdTable->setColumnCount(8);
    m_holdTable->setHorizontalHeaderLabels({"名称 / 代码", "数量", "成本价", "现价", "持仓市值", "今日盈亏", "累计盈亏", "累计收益率"});
    m_holdTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_holdTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_holdTable->verticalHeader()->hide();
    m_holdTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_holdTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_holdTable->setAlternatingRowColors(true);
    m_holdTable->setContextMenuPolicy(Qt::CustomContextMenu);
    cl->addWidget(m_holdTable, 1);

    auto *tip = new QLabel("双击行编辑持仓 · 右键可删除或查看 K 线", card);
    tip->setProperty("faint", true);
    tip->setStyleSheet("font-size:11.5px;");
    cl->addWidget(tip);

    connect(btnAdd, &QPushButton::clicked, this, [this] { openHoldingDialog(false); });
    connect(m_holdTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        openHoldingDialog(true, m_holdTable->item(row, 0)->data(Qt::UserRole).toString());
    });
    connect(m_holdTable, &QTableWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const int row = m_holdTable->rowAt(pos.y());
        if (row < 0)
            return;
        const QString code = m_holdTable->item(row, 0)->data(Qt::UserRole).toString();
        QMenu menu(this);
        menu.addAction("编辑持仓", this, [this, code] { openHoldingDialog(true, code); });
        menu.addAction("查看 K 线", this, [this, code] {
            const Quote *q = quote(code);
            loadKline(code, q && q->valid ? q->name : code);
        });
        menu.addSeparator();
        menu.addAction("删除持仓", this, [this, code] {
            StockDB::instance().removeHolding(code);
            rebuildHoldTable();
        });
        menu.exec(m_holdTable->viewport()->mapToGlobal(pos));
    });

    lay->addWidget(card, 1);
    return page;
}

QWidget *MainWindow::buildMarketPage()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(24, 22, 24, 22);
    lay->setSpacing(16);
    const QStringList names = {"上证指数 (sh000001)", "深证成指 (sz399001)", "创业板指 (sz399006)"};
    for (int i = 0; i < 3; ++i) {
        auto *card = makeCard();
        auto *cl = new QVBoxLayout(card);
        cl->setContentsMargins(18, 12, 18, 12);
        auto *t = new QLabel(names[i], card);
        t->setProperty("cardTitle", true);
        cl->addWidget(t);
        auto *lc = new LineChart(card);
        lc->setMinimumHeight(140);
        cl->addWidget(lc, 1);
        m_marketCharts << lc;
        lay->addWidget(card, 1);
    }
    return page;
}

QWidget *MainWindow::buildKlinePage()
{
    auto *page = new QWidget(this);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(24, 20, 24, 20);
    lay->setSpacing(14);

    auto *headCard = makeCard();
    auto *hl = new QHBoxLayout(headCard);
    hl->setContentsMargins(18, 12, 18, 12);
    m_klNameLbl = new QLabel("贵州茅台  sh600519", headCard);
    m_klNameLbl->setStyleSheet("font-size:17px; font-weight:700;");
    m_klPriceLbl = new QLabel("--", headCard);
    m_klPriceLbl->setStyleSheet("font-size:20px; font-weight:700; margin-left:8px;");
    hl->addWidget(m_klNameLbl);
    hl->addWidget(m_klPriceLbl);
    hl->addStretch();

    m_klCodeEdit = new QLineEdit(headCard);
    m_klCodeEdit->setPlaceholderText("输入代码切换");
    m_klCodeEdit->setFixedWidth(150);
    auto *btnGo = new QPushButton("切换", headCard);
    auto goCustom = [this] {
        const QString c = StockService::guessCode(m_klCodeEdit->text());
        if (c.size() >= 8)
            loadKline(c, c);
        m_klCodeEdit->clear();
    };
    connect(m_klCodeEdit, &QLineEdit::returnPressed, this, goCustom);
    connect(btnGo, &QPushButton::clicked, this, goCustom);
    hl->addWidget(m_klCodeEdit);
    hl->addWidget(btnGo);

    const QList<QPair<QString, QString>> segs = {
        {"分时", "min"}, {"日K", "day"}, {"周K", "week"}, {"月K", "month"}
    };
    for (const auto &s : segs) {
        auto *b = new QPushButton(s.first, headCard);
        b->setProperty("seg", true);
        b->setCheckable(true);
        b->setChecked(s.second == "day");
        b->setFixedWidth(58);
        connect(b, &QPushButton::clicked, this, [this, b, per = s.second] {
            for (auto *o : m_segBtns)
                o->setChecked(o == b);
            m_klPeriod = per;
            loadKlineData();
        });
        m_segBtns << b;
        hl->addWidget(b);
    }
    lay->addWidget(headCard);

    auto *body = new QHBoxLayout;
    body->setSpacing(14);

    auto *klCard = makeCard();
    auto *klLay = new QVBoxLayout(klCard);
    klLay->setContentsMargins(10, 10, 10, 10);
    m_klStack = new QStackedWidget(klCard);
    m_klChart = new KLineChart(m_klStack);
    m_klMinChart = new LineChart(m_klStack);
    m_klMinChart->setMinimumHeight(400);
    m_klStack->addWidget(m_klChart);
    m_klStack->addWidget(m_klMinChart);
    klLay->addWidget(m_klStack, 1);
    body->addWidget(klCard, 1);

    auto *rightCol = new QVBoxLayout;
    rightCol->setSpacing(12);

    auto *bookCard = makeCard();
    bookCard->setFixedWidth(268);
    auto *bl = new QVBoxLayout(bookCard);
    bl->setContentsMargins(14, 12, 14, 12);
    auto *bt = new QLabel("五档盘口", bookCard);
    bt->setProperty("cardTitle", true);
    bt->setStyleSheet("font-size:13.5px;");
    bl->addWidget(bt);
    m_book = new OrderBook(bookCard);
    bl->addWidget(m_book);
    bl->addStretch();
    rightCol->addWidget(bookCard);

    auto *kvCard = makeCard();
    kvCard->setFixedWidth(268);
    auto *klay = new QGridLayout(kvCard);
    klay->setContentsMargins(14, 12, 14, 14);
    klay->setSpacing(8);
    const QStringList kvNames = {"今开", "昨收", "最高", "最低", "成交量", "成交额"};
    for (int i = 0; i < kvNames.size(); ++i) {
        auto *box = new QFrame(kvCard);
        box->setProperty("subBox", true);
        auto *vl = new QVBoxLayout(box);
        vl->setContentsMargins(8, 6, 8, 6);
        vl->setSpacing(2);
        auto *k = new QLabel(kvNames[i], box);
        k->setProperty("faint", true);
        k->setStyleSheet("font-size:10.5px;");
        auto *v = new QLabel("--", box);
        v->setAlignment(Qt::AlignCenter);
        v->setStyleSheet("font-size:13px; font-weight:600;");
        vl->addWidget(k);
        vl->addWidget(v);
        m_kvVals << v;
        klay->addWidget(box, i / 3, i % 3);
    }
    rightCol->addWidget(kvCard);
    rightCol->addStretch();

    body->addLayout(rightCol);
    lay->addLayout(body, 1);
    return page;
}

void MainWindow::selectPage(int idx)
{
    m_pages->setCurrentIndex(idx);
    for (int i = 0; i < m_navBtns.size(); ++i)
        m_navBtns[i]->setChecked(i == idx);

    static const char *titles[] = {"自选工作台", "持仓组合", "大盘行情", "K 线看盘"};
    static const char *subs[] = {
        "自选股实时行情 · 一目了然的价格区间与涨跌分布",
        "收益归因 · 持仓分布 · 直观的持仓管理",
        "上证指数 · 深证成指 · 创业板指实时分时走势",
        "前复权日 / 周 / 月 K · 分时切换 · 原生五档盘口"
    };
    if (idx >= 0 && idx < 4) {
        m_pageTitle->setText(QString::fromUtf8(titles[idx]));
        m_pageSub->setText(QString::fromUtf8(subs[idx]));
    }
    m_mktPill->setText(marketOpen() ? "● 交易时段" : "● 非交易时段（最近收盘数据）");
    m_mktPill->setStyleSheet(QString("background:%1; color:%2; padding:6px 12px; border-radius:12px; font-size:12px;")
                             .arg(ThemeManager::instance()->panelAlt().name(), ThemeManager::instance()->muted().name()));
}

bool MainWindow::marketOpen() const
{
    const QDate d = QDate::currentDate();
    if (d.dayOfWeek() > 5)
        return false;
    const QTime t = QTime::currentTime();
    return t >= QTime(9, 15) && t <= QTime(15, 5);
}

const Quote *MainWindow::quote(const QString &code) const
{
    const auto it = m_quotes.constFind(code);
    return it == m_quotes.cend() ? nullptr : &it.value();
}

void MainWindow::refresh()
{
    ++m_tick;
    const bool open = marketOpen();
    if (!open && m_tick % 12 != 1)
        return;

    QStringList codes = m_order;
    const QMap<QString, Holding> holds = StockDB::instance().holdings();
    for (const QString &c : holds.keys())
        if (!codes.contains(c))
            codes << c;
    for (const QString &c : QStringList{"sh000001", "sz399001", "sz399006", m_klCode})
        if (!codes.contains(c))
            codes << c;
    StockService::instance()->fetchQuotes(codes);
}

void MainWindow::fetchSparklines()
{
    for (const QString &c : m_order)
        StockService::instance()->fetchSparkline(c);
}

void MainWindow::applyQuotes(const QList<Quote> &quotes)
{
    for (const Quote &q : quotes)
        if (!q.empty)
            m_quotes.insert(q.code, q);

    for (IndexCardWidget *c : m_idxCards) {
        const Quote *q = quote(c->code());
        if (q && q->valid)
            c->setQuote(*q, m_minutes.value(c->code()));
    }

    const Quote *kq = quote(m_klCode);
    if (kq && kq->valid)
        updateKlineSide(*kq);

    rebuildWatchTable();
    rebuildHoldTable();
    updateBoardOverview();
    m_dbStatus->setText("更新 " + QDateTime::currentDateTime().toString("HH:mm:ss"));
}

void MainWindow::handleMinute(const MinuteData &md)
{
    m_minutes.insert(md.code, md.prices);
    for (IndexCardWidget *c : m_idxCards)
        if (c->code() == md.code)
            c->setMinute(md.prices);
    const QStringList idxCodes = {"sh000001", "sz399001", "sz399006"};
    const int k = idxCodes.indexOf(md.code);
    if (k >= 0 && k < m_marketCharts.size())
        m_marketCharts[k]->setData(md);
    if (md.code == "sh000001" && m_miniChart)
        m_miniChart->setData(md);
    if (md.code == m_klCode && m_klMinChart)
        m_klMinChart->setData(md);
}

void MainWindow::rebuildWatchTable()
{
    QStringList list;
    for (const QString &c : m_order) {
        if (m_filter == 1 && !(c.startsWith("sh") && c.mid(2).startsWith("6")))
            continue;
        if (m_filter == 2 && !(c.startsWith("sz") && (c.mid(2).startsWith("0") || c.mid(2).startsWith("3"))))
            continue;
        if (m_filter == 3 && !c.startsWith("bj"))
            continue;
        list << c;
    }
    m_watchCount->setText(QString::number(m_order.size()));
    m_watchTable->setUpdatesEnabled(false);
    m_watchTable->setRowCount(list.size());
    auto *tm = ThemeManager::instance();

    for (int r = 0; r < list.size(); ++r) {
        const QString code = list.at(r);
        const Quote *q = quote(code);
        m_watchTable->setRowHeight(r, 58);

        auto *c0 = new QTableWidgetItem(((q && q->valid) ? q->name : code) + "\n" + code);
        c0->setData(Qt::UserRole, code);
        c0->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_watchTable->setItem(r, 0, c0);

        auto *p1 = new QTableWidgetItem(q && q->valid ? QString::number(q->price, 'f', 2) : "--");
        p1->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        QFont f = p1->font(); f.setBold(true); p1->setFont(f);
        m_watchTable->setItem(r, 1, p1);

        const double pct = q && q->valid ? q->changePct() : 0;
        auto *p2 = new QTableWidgetItem(q && q->valid ? pctText(pct) : "--");
        if (q && q->valid)
            colorItem(p2, pct);
        else
            p2->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_watchTable->setItem(r, 2, p2);

        auto *rb = new RangeBar(m_watchTable);
        if (q && q->valid)
            rb->setRange(q->low, q->high, q->price);
        m_watchTable->setCellWidget(r, 3, wrapCell(rb));

        auto *sp = new Sparkline(m_watchTable);
        if (m_sparks.contains(code))
            sp->setValues(m_sparks.value(code));
        m_watchTable->setCellWidget(r, 4, wrapCell(sp));

        auto *v5 = new QTableWidgetItem(q && q->valid ? volText(q->volume) : "--");
        v5->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        v5->setForeground(tm->muted());
        m_watchTable->setItem(r, 5, v5);

        auto *v6 = new QTableWidgetItem(q && q->valid ? amountText(q->amount) : "--");
        v6->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        v6->setForeground(tm->muted());
        m_watchTable->setItem(r, 6, v6);
    }
    m_watchTable->setUpdatesEnabled(true);
}

void MainWindow::rebuildHoldTable()
{
    const QMap<QString, Holding> holds = StockDB::instance().holdings();
    m_holdTable->setRowCount(holds.size());
    double todayAll = 0, preAll = 0, curAll = 0, costAll = 0;
    auto *tm = ThemeManager::instance();
    int r = 0;
    for (auto it = holds.cbegin(); it != holds.cend(); ++it, ++r) {
        const Holding &h = it.value();
        const Quote *q = quote(h.code);
        const double price = q && q->valid ? q->price : 0;
        const double pre = q && q->valid ? q->preClose : 0;
        const double curTotal = price * h.qty;
        const double preTotal = pre * h.qty;
        const double todayPL = curTotal - preTotal;
        const double totalPL = curTotal - h.totalCost;
        const double todayPct = preTotal > 0 ? todayPL / preTotal * 100 : 0;
        const double totalPct = h.totalCost > 0 ? totalPL / h.totalCost * 100 : 0;
        todayAll += todayPL; preAll += preTotal; curAll += curTotal; costAll += h.totalCost;

        m_holdTable->setRowHeight(r, 52);
        auto *c0 = new QTableWidgetItem((q && q->valid ? q->name : h.code) + "\n" + h.code);
        c0->setData(Qt::UserRole, h.code);
        c0->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_holdTable->setItem(r, 0, c0);

        auto put = [&](int col, const QString &text, double v = 0, bool colored = false) {
            auto *it2 = new QTableWidgetItem(text);
            if (colored)
                colorItem(it2, v);
            else
                it2->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_holdTable->setItem(r, col, it2);
        };
        put(1, QString::number(h.qty));
        put(2, h.qty > 0 ? QString::number(h.costPrice(), 'f', 3) : "--");
        put(3, price > 0 ? QString::number(price, 'f', 2) : "--");
        put(4, curTotal > 0 ? QString::number(curTotal, 'f', 2) : "--");
        put(5, QString("%1%2").arg(todayPL >= 0 ? "+" : "").arg(todayPL, 0, 'f', 2), todayPL, true);
        put(6, QString("%1%2").arg(totalPL >= 0 ? "+" : "").arg(totalPL, 0, 'f', 2), totalPL, true);
        put(7, pctText(totalPct), totalPct, true);
    }

    if (!holds.isEmpty()) {
        const int row = holds.size();
        m_holdTable->setRowCount(row + 1);
        m_holdTable->setRowHeight(row, 46);
        auto *sum = new QTableWidgetItem("合计");
        sum->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_holdTable->setItem(row, 0, sum);
        const double totalPct = costAll > 0 ? (curAll - costAll) / costAll * 100 : 0;
        auto put = [&](int col, const QString &text, double v = 0, bool colored = false) {
            auto *it2 = new QTableWidgetItem(text);
            QFont f = it2->font(); f.setBold(true); it2->setFont(f);
            if (colored)
                colorItem(it2, v);
            else
                it2->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_holdTable->setItem(row, col, it2);
        };
        put(4, QString::number(curAll, 'f', 2));
        put(5, QString("%1%2").arg(todayAll >= 0 ? "+" : "").arg(todayAll, 0, 'f', 2), todayAll, true);
        put(6, QString("%1%2").arg(curAll - costAll >= 0 ? "+" : "").arg(curAll - costAll, 0, 'f', 2), curAll - costAll, true);
        put(7, pctText(totalPct), totalPct, true);
    }

    m_kpiMv->setText("¥" + QString::number(curAll, 'f', 2));
    m_kpiCost->setText("¥" + QString::number(costAll, 'f', 2));
    const double totPL = curAll - costAll;
    const double totPct = costAll > 0 ? totPL / costAll * 100 : 0;
    m_kpiPL->setText(QString("%1¥%2（%3）").arg(totPL >= 0 ? "+" : "").arg(totPL, 0, 'f', 0).arg(pctText(totPct)));
    m_kpiPL->setStyleSheet(QString("font-size:20px; font-weight:700; color:%1;").arg(totPL >= 0 ? tm->up().name() : tm->down().name()));
    m_kpiToday->setText(QString("%1¥%2（%3）").arg(todayAll >= 0 ? "+" : "").arg(todayAll, 0, 'f', 0).arg(pctText(preAll > 0 ? todayAll / preAll * 100 : 0)));
    m_kpiToday->setStyleSheet(QString("font-size:20px; font-weight:700; color:%1;").arg(todayAll >= 0 ? tm->up().name() : tm->down().name()));
}

void MainWindow::updateBoardOverview()
{
    const QMap<QString, Holding> holds = StockDB::instance().holdings();
    double cur = 0, pre = 0, cost = 0;
    for (auto it = holds.cbegin(); it != holds.cend(); ++it) {
        const Quote *q = quote(it->code);
        if (q && q->valid) {
            cur += q->price * it->qty;
            pre += q->preClose * it->qty;
        }
        cost += it->totalCost;
    }
    const double tPL = cur - pre, hPL = cur - cost;
    m_ovMv->setText("¥" + QString::number(cur, 'f', 2));
    m_ovToday->setText(QString("今日盈亏  ") + (tPL >= 0 ? "+" : "") + QString::number(tPL, 'f', 2));
    m_ovToday->setStyleSheet(QString("color:%1; font-weight:600;").arg(tPL >= 0 ? ThemeManager::instance()->up().name() : ThemeManager::instance()->down().name()));
    m_ovTotal->setText(QString("累计盈亏  ") + (hPL >= 0 ? "+" : "") + QString::number(hPL, 'f', 2));
    m_ovTotal->setStyleSheet(QString("color:%1; font-weight:600;").arg(hPL >= 0 ? ThemeManager::instance()->up().name() : ThemeManager::instance()->down().name()));
}

void MainWindow::openHoldingDialog(bool edit, const QString &code)
{
    auto *dlg = new AddHoldingDialog(this);
    const QMap<QString, Holding> holds = StockDB::instance().holdings();
    if (edit) {
        const Holding h = holds.value(code);
        dlg->setCodes(m_order, code);
        dlg->setForEdit(code, h.qty, h.costPrice());
    } else {
        QStringList codes = m_order;
        for (const QString &c : holds.keys())
            if (!codes.contains(c))
                codes << c;
        dlg->setCodes(codes);
        const Quote *q = quote(codes.value(0));
        if (q && q->price > 0)
            dlg->prefillPrice(q->price);
    }
    if (dlg->exec() == QDialog::Accepted) {
        if (edit)
            StockDB::instance().updateHolding(dlg->code(), dlg->qty(), dlg->price());
        else {
            StockDB::instance().addHolding(dlg->code(), dlg->qty(), dlg->price());
            StockDB::instance().addWatch(dlg->code());
            m_order = StockDB::instance().watchlist();
            rebuildWatchTable();
            fetchSparklines();
        }
        rebuildHoldTable();
        refresh();
    }
    dlg->deleteLater();
}

void MainWindow::loadKline(const QString &code, const QString &name)
{
    m_klCode = code;
    m_klName = name;
    m_klNameLbl->setText(QString("%1  %2").arg(name, code));
    m_klCodeEdit->clear();
    selectPage(3);
    const Quote *q = quote(m_klCode);
    if (q && q->valid)
        updateKlineSide(*q);
    else
        m_book->clearQuote();
    loadKlineData();
    StockService::instance()->fetchQuotes({m_klCode});
}

void MainWindow::loadKlineData()
{
    m_klStack->setCurrentIndex(m_klPeriod == "min" ? 1 : 0);
    if (m_klPeriod == "min")
        StockService::instance()->fetchMinute(m_klCode);
    else {
        const int count = m_klPeriod == "day" ? 180 : (m_klPeriod == "week" ? 140 : 100);
        StockService::instance()->fetchKline(m_klCode, m_klPeriod, count);
    }
}

void MainWindow::updateKlineSide(const Quote &q)
{
    m_klPriceLbl->setText(QString::number(q.price, 'f', 2));
    m_klPriceLbl->setStyleSheet(QString("font-size:20px; font-weight:700; color:%1;")
                                .arg(q.changePct() >= 0 ? ThemeManager::instance()->up().name() : ThemeManager::instance()->down().name()));
    m_book->setQuote(q);
    m_kvVals[0]->setText(QString::number(q.open, 'f', 2));
    m_kvVals[1]->setText(QString::number(q.preClose, 'f', 2));
    m_kvVals[2]->setText(QString::number(q.high, 'f', 2));
    m_kvVals[3]->setText(QString::number(q.low, 'f', 2));
    m_kvVals[4]->setText(volText(q.volume));
    m_kvVals[5]->setText(amountText(q.amount));
    m_kvVals[2]->setStyleSheet("font-size:13px; font-weight:600; color:" + ThemeManager::instance()->up().name());
    m_kvVals[3]->setStyleSheet("font-size:13px; font-weight:600; color:" + ThemeManager::instance()->down().name());
}

void MainWindow::showBall()
{
    m_ball->show();
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    if (!m_reallyQuit) {
        hide();
        e->ignore();
        return;
    }
    QSettings s("findfish", "StockBall2");
    s.setValue("main/maximized", isMaximized());
    if (!isMaximized())
        s.setValue("main/geometry", frameGeometry());
    s.setValue("ball/pos", m_ball ? m_ball->pos() : QPoint());
    e->accept();
}

void MainWindow::quitApp()
{
    m_reallyQuit = true;
    QSettings s("findfish", "StockBall2");
    s.setValue("main/maximized", isMaximized());
    if (!isMaximized())
        s.setValue("main/geometry", frameGeometry());
    s.setValue("ball/pos", m_ball ? m_ball->pos() : QPoint());
    QApplication::quit();
}
