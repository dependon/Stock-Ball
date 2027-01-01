#include "sparkline.h"
#include "thememanager.h"

#include <QPainter>
#include <algorithm>

Sparkline::Sparkline(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(32);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); });
}

void Sparkline::setValues(const QVector<double> &vals)
{
    m_vals = vals;
    update();
}

void Sparkline::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (m_vals.size() < 2) {
        p.setPen(ThemeManager::instance()->faint());
        p.drawText(rect(), Qt::AlignCenter, "--");
        return;
    }
    double hi = *std::max_element(m_vals.cbegin(), m_vals.cend());
    double lo = *std::min_element(m_vals.cbegin(), m_vals.cend());
    const double span = (hi - lo) > 1e-9 ? (hi - lo) : 1.0;
    const bool up = m_vals.last() >= m_vals.first();
    const QColor col = up ? ThemeManager::instance()->up() : ThemeManager::instance()->down();

    const int padX = 2, padY = 4;
    const double w = width() - 2 * padX, h = height() - 2 * padY;
    auto x = [&](int i) { return padX + w * i / (m_vals.size() - 1); };
    auto y = [&](double v) { return padY + h * (1.0 - (v - lo) / span); };

    QPolygonF line;
    for (int i = 0; i < m_vals.size(); ++i)
        line << QPointF(x(i), y(m_vals.at(i)));

    QPolygonF fill = line;
    fill << QPointF(x(m_vals.size() - 1), height() - padY) << QPointF(x(0), height() - padY);
    QLinearGradient g(0, padY, 0, height());
    QColor c0 = col; c0.setAlpha(60);
    QColor c1 = col; c1.setAlpha(0);
    g.setColorAt(0, c0); g.setColorAt(1, c1);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawPolygon(fill);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(col, 1.6));
    p.drawPolyline(line);
}
