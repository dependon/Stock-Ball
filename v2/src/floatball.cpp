#include "floatball.h"
#include "thememanager.h"
#include "stockdb.h"

#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QMenu>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScreen>
#include <QGuiApplication>

FloatBall::FloatBall(QWidget *parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint)
{
    setFixedSize(98, 98);
    setAttribute(Qt::WA_TranslucentBackground);   // 无矩形白底
    setAttribute(Qt::WA_ShowWithoutActivating);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);

    connect(StockService::instance(), &StockService::quotesUpdated, this, &FloatBall::onQuotes);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); if (m_popup) m_popup->deleteLater(), m_popup = nullptr; });

    m_showTimer = new QTimer(this);
    m_showTimer->setSingleShot(true);
    m_showTimer->setInterval(200);
    connect(m_showTimer, &QTimer::timeout, this, &FloatBall::showHoverPopup);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(300);
    connect(m_hideTimer, &QTimer::timeout, this, &FloatBall::hideHoverPopup);
}

void FloatBall::onQuotes(const QList<Quote> &quotes)
{
    QMap<QString, double> latest;
    for (const Quote &q : quotes)
        if (q.valid && q.preClose > 0)
            latest.insert(q.code, q.changePct());

    const QMap<QString, Holding> holds = StockDB::instance().holdings();
    if (!holds.isEmpty()) {
        double cur = 0, pre = 0;
        QVector<QPair<QString, double>> tops;
        for (auto it = holds.cbegin(); it != holds.cend(); ++it) {
            const double pct = latest.value(it->code, 0.0);
            // 近似用当日涨跌幅的持仓加权（金额未知时用成本市值加权）保证无需再存现价
            const double base = it->totalCost > 0 ? it->totalCost : 1;
            cur += base * (1 + pct / 100.0);
            pre += base;
            tops.append(qMakePair(it->code, pct));
        }
        m_pct = pre > 0 ? (cur - pre) / pre * 100.0 : 0;
        m_valid = true;
        m_isIndex = false;
        m_label = "持仓";
        m_topList = tops;
        setToolTip("持仓今日估算收益（按成本权重）\n点击查看主界面");
        update();
        return;
    }
    // 无持仓显示上证指数
    for (const Quote &q : quotes) {
        if (q.code == "sh000001" && q.valid) {
            m_pct = q.changePct();
            m_valid = true;
            m_isIndex = true;
            m_label = "上证";
            setToolTip(QString("上证指数 %1  %2").arg(q.price, 0, 'f', 2).arg(q.time));
            update();
            return;
        }
    }
}

void FloatBall::refreshFromCache()
{
    update();
}

void FloatBall::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF box = rect().adjusted(10, 10, -10, -10);

    QColor c0, c1, c2;
    if (!m_valid) {
        c0 = QColor("#8EA8FF"); c1 = QColor("#5B6EE1"); c2 = QColor("#36459E");
    } else if (m_isIndex) {
        c0 = QColor("#8EA8FF"); c1 = QColor("#5B6EE1"); c2 = QColor("#36459E");
    } else if (m_pct >= 0) {
        c0 = QColor("#FF8593"); c1 = QColor("#E03248"); c2 = QColor("#B21E32");
    } else {
        c0 = QColor("#5BE3BC"); c1 = QColor("#12A882"); c2 = QColor("#0B7E62");
    }

    // 外圈微光
    QColor glow = c1; glow.setAlpha(m_hover ? 80 : 42);
    p.setPen(Qt::NoPen);
    p.setBrush(glow);
    p.drawEllipse(box.adjusted(-5, -5, 5, 5));

    QRadialGradient grad(QPointF(box.center().x() - box.width() * 0.18, box.center().y() - box.height() * 0.22), box.width() * 0.75);
    grad.setColorAt(0, c0); grad.setColorAt(0.55, c1); grad.setColorAt(1, c2);
    p.setBrush(grad);
    p.setPen(Qt::NoPen);
    p.drawEllipse(box);

    // 内高光细环
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 55), 1));
    p.drawEllipse(box.adjusted(4, 4, -4, -4));

    p.setPen(QColor("#ffffff"));
    if (m_valid) {
        p.setFont(QFont(font().family(), 14, QFont::Bold));
        p.drawText(QRectF(box.left(), box.top() + 15, box.width(), 32), Qt::AlignCenter,
                   QString("%1%2%").arg(m_pct >= 0 ? "+" : "").arg(m_pct, 0, 'f', 2));
        p.setFont(QFont(font().family(), 9));
        p.setPen(QColor(255, 255, 255, 215));
        p.drawText(QRectF(box.left(), box.top() + 48, box.width(), 20), Qt::AlignCenter, m_label);
    } else {
        p.setFont(QFont(font().family(), 11, QFont::Bold));
        p.drawText(box, Qt::AlignCenter, "连接中");
    }
}

void FloatBall::showHoverPopup()
{
    if (m_topList.isEmpty() || m_label == "上证")
        return;
    hideHoverPopup();

    m_popup = new QWidget(nullptr, Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
    m_popup->setAttribute(Qt::WA_ShowWithoutActivating);
    auto *lay = new QVBoxLayout(m_popup);
    lay->setContentsMargins(12, 10, 12, 10);
    lay->setSpacing(4);

    const QMap<QString, Holding> holds = StockDB::instance().holdings();
    auto *head = new QLabel("我的持仓", m_popup);
    head->setProperty("muted", true);
    head->setStyleSheet("font-size:11px;");
    lay->addWidget(head);

    const int n = std::min(6, int(m_topList.size()));
    for (int i = 0; i < n; ++i) {
        const QString code = m_topList[i].first;
        const double pct = m_topList[i].second;
        auto *row = new QWidget(m_popup);
        auto *hl = new QHBoxLayout(row);
        hl->setContentsMargins(0, 2, 0, 2);
        auto *name = new QLabel(holds.value(code).code, row);
        // 用代码末 6 位展示，避免无名称缓存时为空
        name->setText(code.mid(2));
        auto *val = new QLabel(QString("%1%2%").arg(pct >= 0 ? "+" : "").arg(pct, 0, 'f', 2), row);
        val->setStyleSheet(QString("color:%1;font-weight:600;").arg(pct >= 0 ? ThemeManager::instance()->up().name() : ThemeManager::instance()->down().name()));
        hl->addWidget(name);
        hl->addStretch();
        hl->addWidget(val);
        lay->addWidget(row);
    }
    auto *foot = new QLabel("点击浮动球打开主界面", m_popup);
    foot->setAlignment(Qt::AlignCenter);
    foot->setStyleSheet(QString("color:#5B8CFF; font-size:11px; background:rgba(91,140,255,32); padding:5px; border-radius:6px; margin-top:4px;"));
    lay->addWidget(foot);

    m_popup->setObjectName("sbPopup");
    m_popup->setStyleSheet(QString("QWidget#sbPopup { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
                           .arg(ThemeManager::instance()->panel().name(), ThemeManager::instance()->border().name()));

    m_popup->adjustSize();
    QRect scr = QGuiApplication::primaryScreen()->availableGeometry();
    QPoint pos = frameGeometry().topLeft() - QPoint(m_popup->width() + 14, 0);
    if (pos.x() < scr.left())
        pos.setX(frameGeometry().right() + 14);
    pos.setY(std::clamp(pos.y(), scr.top(), scr.bottom() - m_popup->height()));
    m_popup->move(pos);
    m_popup->show();
}

void FloatBall::hideHoverPopup()
{
    if (m_popup) {
        m_popup->deleteLater();
        m_popup = nullptr;
    }
}

void FloatBall::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        m_pressed = true;
        m_moved = false;
        m_pressPos = e->globalPosition().toPoint() - frameGeometry().topLeft();
        m_showTimer->stop();
        hideHoverPopup();
    }
}

void FloatBall::mouseMoveEvent(QMouseEvent *e)
{
    if (m_pressed) {
        const QPoint np = e->globalPosition().toPoint() - m_pressPos;
        if ((np - pos()).manhattanLength() > 4)
            m_moved = true;
        // 防出屏约束
        const QRect scr = QGuiApplication::primaryScreen()->availableGeometry();
        QPoint clamped = np;
        clamped.setX(std::clamp(clamped.x(), scr.left() - 20, scr.right() - width() + 20));
        clamped.setY(std::clamp(clamped.y(), scr.top(), scr.bottom() - height()));
        move(clamped);
    }
}

void FloatBall::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && m_pressed) {
        m_pressed = false;
        if (!m_moved) {
            emit openMainRequested();
        } else {
            QSettings s("findfish", "StockBall2");
            s.setValue("ball/pos", pos());
        }
    }
}

void FloatBall::enterEvent(QEnterEvent *)
{
    m_hover = true;
    m_hideTimer->stop();
    if (!m_pressed)
        m_showTimer->start();
    update();
}

void FloatBall::leaveEvent(QEvent *)
{
    m_hover = false;
    m_showTimer->stop();
    m_hideTimer->start();
    update();
}

void FloatBall::contextMenuEvent(QContextMenuEvent *e)
{
    hideHoverPopup();
    QMenu menu(this);
    menu.addAction("打开主界面", this, [this] { emit openMainRequested(); });
    menu.addAction("隐藏小球", this, [this] { emit hideRequested(); });
    menu.addSeparator();
    menu.addAction("外观主题切换", this, [] {
        auto *tm = ThemeManager::instance();
        tm->setTheme(tm->isDark() ? ThemeManager::CloudWhite : ThemeManager::StarNight);
    });
    menu.addSeparator();
    menu.addAction("退出", this, [this] { emit quitRequested(); });
    menu.exec(e->globalPos());
}
