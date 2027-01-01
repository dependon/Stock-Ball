#include "klinechart.h"
#include "thememanager.h"

#include <QPainter>
#include <QMouseEvent>
#include <algorithm>

KLineChart::KLineChart(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumSize(500, 360);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); });
}

static QVector<double> makeMA(const QVector<KBar> &bars, int n)
{
    QVector<double> out(bars.size(), std::numeric_limits<double>::quiet_NaN());
    if (n <= 0)
        return out;
    double sum = 0;
    for (int i = 0; i < bars.size(); ++i) {
        sum += bars.at(i).close;
        if (i >= n)
            sum -= bars.at(i - n).close;
        if (i >= n - 1)
            out[i] = sum / n;
    }
    return out;
}

void KLineChart::setBars(const QVector<KBar> &bars)
{
    m_bars = bars;
    m_ma5  = makeMA(bars, 5);
    m_ma10 = makeMA(bars, 10);
    m_ma20 = makeMA(bars, 20);
    m_ma30 = makeMA(bars, 30);
    m_count = std::min(90, int(m_bars.size()));
    resetView();
}

void KLineChart::resetView()
{
    m_start = std::max(0, int(m_bars.size()) - m_count);
    m_hover = -1;
    update();
}

void KLineChart::clampStart()
{
    m_count = std::clamp(m_count, 20, std::max(20, int(m_bars.size())));
    m_start = std::clamp(m_start, 0, std::max(0, int(m_bars.size()) - m_count));
}

QRect KLineChart::plotRect() const
{
    return rect().adjusted(8, 26, -56, -24);
}

void KLineChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    auto *tm = ThemeManager::instance();
    p.fillRect(rect(), tm->panel());

    if (m_bars.isEmpty()) {
        p.setPen(tm->faint());
        p.drawText(rect(), Qt::AlignCenter, "暂无 K 线数据");
        return;
    }
    clampStart();
    const int end = std::min(m_start + m_count, int(m_bars.size()));

    const QRect plot = plotRect();
    const int priceH = int(plot.height() * 0.74);
    const int volTop = plot.top() + priceH + 22;
    const int volH = plot.bottom() - volTop;

    // 价格区间（含可见均线）
    double hi = -1e18, lo = 1e18;
    for (int i = m_start; i < end; ++i) {
        hi = std::max(hi, m_bars.at(i).high);
        lo = std::min(lo, m_bars.at(i).low);
        for (const auto *ma : {&m_ma5, &m_ma10, &m_ma20, &m_ma30}) {
            const double v = ma->at(i);
            if (!std::isnan(v)) { hi = std::max(hi, v); lo = std::min(lo, v); }
        }
    }
    if (hi <= lo) { hi += 1; lo -= 1; }
    const double pad = (hi - lo) * 0.06;
    hi += pad; lo -= pad;

    auto xAt = [&](int i) { return plot.left() + plot.width() * (i - m_start + 0.5) / m_count; };
    auto yAt = [&](double v) { return plot.top() + priceH - priceH * (v - lo) / (hi - lo); };
    const double maxVol = [&] {
        double mv = 0;
        for (int i = m_start; i < end; ++i) mv = std::max(mv, m_bars.at(i).volume);
        return mv > 0 ? mv : 1;
    }();

    // 网格 + 价格轴
    p.setFont(QFont(font().family(), 8));
    p.setPen(QPen(tm->border(), 1));
    for (int g = 0; g <= 4; ++g) {
        const double y = plot.top() + priceH * g / 4.0;
        p.drawLine(plot.left(), int(y), plot.right(), int(y));
        p.setPen(tm->muted());
        const double v = hi - (hi - lo) * g / 4.0;
        p.drawText(QRect(plot.right() + 2, int(y) - 7, 52, 14), Qt::AlignLeft,
                   QString::number(v, 'f', 2));
        p.setPen(QPen(tm->border(), 1));
    }

    // 蜡烛 + 成交量
    const double cw = plot.width() / double(m_count);
    const double bodyW = std::max(cw * 0.66, 1.0);
    for (int i = m_start; i < end; ++i) {
        const KBar &b = m_bars.at(i);
        const bool up = b.close >= b.open;
        const QColor c = up ? tm->up() : tm->down();
        p.setPen(c);
        p.setBrush(up ? tm->panel() : c); // 阳线空心、阴线实心
        const double xc = xAt(i);
        const double yO = yAt(b.open), yC = yAt(b.close);
        p.drawLine(QPointF(xc, yAt(b.high)), QPointF(xc, yAt(b.low)));
        const double top = std::min(yO, yC);
        const double h = std::max(std::abs(yC - yO), 1.0);
        p.drawRect(QRectF(xc - bodyW / 2, top, bodyW, h));

        // 成交量
        p.setBrush(c);
        p.setPen(Qt::NoPen);
        const double vh = volH * b.volume / maxVol;
        p.drawRect(QRectF(xc - bodyW / 2, volTop + volH - vh, bodyW, vh));
    }

    // 均线
    const QVector<QPair<QVector<double> *, QColor>> mas = {
        {&m_ma5,  tm->ma5()},
        {&m_ma10, tm->ma10()},
        {&m_ma20, tm->ma20()},
        {&m_ma30, QColor("#16A085")},
    };
    for (const auto &ma : mas) {
        p.setPen(QPen(ma.second, 1.2));
        QPolygonF poly;
        for (int i = m_start; i < end; ++i) {
            const double v = ma.first->at(i);
            if (!std::isnan(v))
                poly << QPointF(xAt(i), yAt(v));
        }
        p.drawPolyline(poly);
    }

    // 均线图例
    p.setFont(QFont(font().family(), 8));
    int lx = plot.left() + 4;
    const QStringList maNames = {"MA5", "MA10", "MA20", "MA30"};
    for (int k = 0; k < mas.size(); ++k) {
        const double v = mas[k].first->at(std::max(0, end - 1));
        const QString label = maNames[k] + " " + (std::isnan(v) ? "--" : QString::number(v, 'f', 2));
        p.setPen(mas[k].second);
        p.drawText(QPoint(lx, 16), label);
        lx += p.fontMetrics().horizontalAdvance(label) + 12;
    }

    // 成交量标签
    p.setPen(tm->muted());
    p.drawText(QRect(plot.right() + 2, volTop + volH / 2 - 7, 52, 14), Qt::AlignLeft,
               QString::number(maxVol, 'f', 0));
    p.drawText(QRect(plot.left() + 4, volTop - 18, 200, 14), Qt::AlignLeft, "成交量(手)");
    // 日期轴
    const int step = std::max(1, m_count / 6);
    for (int i = m_start; i < end; i += step) {
        const QString d = m_bars.at(i).date;
        p.drawText(QRect(int(xAt(i)) - 35, plot.bottom() + 6, 70, 14),
                   Qt::AlignCenter, d.right(5));
    }

    // 十字光标 + 行情信息
    if (m_hover >= m_start && m_hover < end) {
        const KBar &b = m_bars.at(m_hover);
        const double xc = xAt(m_hover);
        p.setPen(QPen(tm->muted(), 1, Qt::DashLine));
        p.drawLine(QPointF(xc, plot.top()), QPointF(xc, volTop + volH));

        const bool up2 = b.close >= b.open;
        const double prevClose = m_hover > 0 ? m_bars.at(m_hover - 1).close : b.open;
        const double pct = prevClose > 0 ? (b.close - prevClose) / prevClose * 100 : 0;
        const QString info = QString("%1  开:%2  收:%3  高:%4  低:%5  涨跌:%6%7  量:%8")
                .arg(b.date)
                .arg(b.open, 0, 'f', 2).arg(b.close, 0, 'f', 2)
                .arg(b.high, 0, 'f', 2).arg(b.low, 0, 'f', 2)
                .arg(pct >= 0 ? "+" : "").arg(pct, 0, 'f', 2)
                .arg(b.volume, 0, 'f', 0);
        QColor bg = up2 ? tm->up() : tm->down();
        const QRect tip = QRect(plot.left() + 4, 22, p.fontMetrics().horizontalAdvance(info) + 16, 22);
        p.setBrush(bg);
        p.setPen(Qt::NoPen);
        p.drawRect(tip);
        p.setPen(QColor("#ffffff"));
        p.drawText(tip, Qt::AlignCenter, info);
    }
}

void KLineChart::wheelEvent(QWheelEvent *e)
{
    const int oldCount = m_count;
    const int delta = e->angleDelta().y() > 0 ? -10 : 10;
    m_count = std::clamp(m_count + delta, 20, std::max(20, int(m_bars.size())));
    // 保持末端对齐
    const int endPrev = m_start + oldCount;
    m_start = std::clamp(endPrev - m_count, 0, std::max(0, int(m_bars.size()) - m_count));
    update();
}

void KLineChart::mouseMoveEvent(QMouseEvent *e)
{
    const QRect plot = plotRect();
    const int priceH = int(plot.height() * 0.74);
    if (m_dragging) {
        const double dx = e->position().x() - m_dragStartX;
        const int shift = int(dx / (plot.width() / double(m_count)));
        m_start = m_dragStart - shift;
        clampStart();
        update();
        return;
    }
    const int cw = std::max(1, int(plot.width() / m_count));
    const int idx = m_start + int((e->position().x() - plot.left()) / cw);
    if (e->position().y() >= plot.top() && e->position().y() <= plot.top() + priceH + 60
            && idx >= m_start && idx < m_bars.size())
        m_hover = idx;
    else
        m_hover = -1;
    update();
}

void KLineChart::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragStartX = int(e->position().x());
        m_dragStart = m_start;
    }
}

void KLineChart::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton)
        m_dragging = false;
}

void KLineChart::leaveEvent(QEvent *)
{
    m_hover = -1;
    update();
}
