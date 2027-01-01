#include "linechart.h"
#include "thememanager.h"

#include <QPainter>
#include <algorithm>

LineChart::LineChart(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(120);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); });
}

void LineChart::setData(const MinuteData &md)
{
    m_data = md;
    update();
}

void LineChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    auto *tm = ThemeManager::instance();
    p.fillRect(rect(), tm->panel());

    const QVector<double> &pts = m_data.prices;
    const double preClose = m_data.preClose;
    if (pts.size() < 2 || preClose <= 0) {
        p.setPen(tm->faint());
        p.drawText(rect(), Qt::AlignCenter, "分时数据加载中...");
        return;
    }

    double maxV = *std::max_element(pts.cbegin(), pts.cend());
    double minV = *std::min_element(pts.cbegin(), pts.cend());
    maxV = std::max(maxV, preClose);
    minV = std::min(minV, preClose);
    const double span = std::max(maxV - minV, preClose * 0.001);
    maxV += span * 0.08;
    minV -= span * 0.08;

    const QRect plot = rect().adjusted(8, 14, -62, -22);
    auto xAt = [&](int i) { return plot.left() + plot.width() * double(i) / (pts.size() - 1); };
    auto yAt = [&](double v) { return plot.bottom() - plot.height() * (v - minV) / (maxV - minV); };

    p.setPen(QPen(tm->border(), 1));
    for (int i = 1; i < 4; ++i)
        p.drawLine(plot.left(), plot.top() + plot.height() * i / 4, plot.right(), plot.top() + plot.height() * i / 4);

    const double yPre = yAt(preClose);
    p.setPen(QPen(tm->faint(), 1, Qt::DashLine));
    p.drawLine(plot.left(), int(yPre), plot.right(), int(yPre));

    const bool up = pts.last() >= preClose;
    const QColor main = up ? tm->up() : tm->down();

    QPolygonF area;
    for (int i = 0; i < pts.size(); ++i)
        area << QPointF(xAt(i), yAt(pts.at(i)));
    QPolygonF fill = area;
    fill << QPointF(plot.right(), plot.bottom()) << QPointF(plot.left(), plot.bottom());
    QLinearGradient g(0, plot.top(), 0, plot.bottom());
    QColor c0 = main; c0.setAlpha(55);
    QColor c1 = main; c1.setAlpha(5);
    g.setColorAt(0, c0); g.setColorAt(1, c1);
    p.setBrush(g);
    p.setPen(Qt::NoPen);
    p.drawPolygon(fill);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(main, 1.8));
    p.drawPolyline(area);
    p.setBrush(main);
    p.drawEllipse(QPointF(plot.right(), yAt(pts.last())), 3.5, 3.5);

    const double last = pts.last();
    const double yLast = yAt(last);
    const QRectF tag(plot.right() + 4, yLast - 10, 56, 20);
    p.setBrush(main);
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(tag, 4, 4);
    p.setPen(QColor("#ffffff"));
    p.drawText(tag, Qt::AlignCenter, QString::number(last, 'f', 2));

    p.setPen(tm->muted());
    p.setFont(QFont(font().family(), 9));
    p.drawText(QRectF(plot.right() + 4, plot.top() - 4, 56, 14), Qt::AlignLeft, QString::number(maxV, 'f', 2));
    p.drawText(QRectF(plot.right() + 4, plot.bottom() - 10, 56, 14), Qt::AlignLeft, QString::number(minV, 'f', 2));

    p.setPen(tm->faint());
    p.drawText(QRectF(plot.left(), plot.bottom() + 4, 60, 14), Qt::AlignLeft, "9:30");
    p.drawText(QRectF(plot.center().x() - 35, plot.bottom() + 4, 70, 14), Qt::AlignCenter, "11:30/13:00");
    p.drawText(QRectF(plot.right() - 60, plot.bottom() + 4, 60, 14), Qt::AlignRight, "15:00");
}
