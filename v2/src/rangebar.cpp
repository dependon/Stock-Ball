#include "rangebar.h"
#include "thememanager.h"

#include <QPainter>
#include <algorithm>

RangeBar::RangeBar(QWidget *parent)
    : QWidget(parent)
{
    setMinimumWidth(120);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); });
}

void RangeBar::setRange(double low, double high, double current)
{
    m_low = low; m_high = high; m_cur = current;
    update();
}

void RangeBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    auto *tm = ThemeManager::instance();
    if (m_high <= 0 || m_high <= m_low) {
        p.setPen(tm->faint());
        p.drawText(rect(), Qt::AlignCenter, "--");
        return;
    }
    const double pos = std::clamp((m_cur - m_low) / (m_high - m_low), 0.0, 1.0);
    const int left = 4, trackW = width() - 8;
    const int cy = 9;
    p.setPen(Qt::NoPen);
    p.setBrush(tm->border());
    p.drawRoundedRect(left, cy - 2, trackW, 4, 2, 2);

    const QColor col = m_cur >= m_low + (m_high - m_low) * 0.5 ? tm->up() : tm->down();
    const double dx = left + trackW * pos;
    QColor halo = col; halo.setAlpha(45);
    p.setBrush(halo);
    p.drawEllipse(QPointF(dx, cy), 8, 8);
    p.setBrush(col);
    p.drawEllipse(QPointF(dx, cy), 4.5, 4.5);

    p.setPen(tm->muted());
    p.setFont(QFont(font().family(), 9));
    p.drawText(QRect(0, 20, 55, 16), Qt::AlignLeft, QString::number(m_low, 'f', 2));
    p.drawText(QRect(width() - 55, 20, 55, 16), Qt::AlignRight, QString::number(m_high, 'f', 2));
}
