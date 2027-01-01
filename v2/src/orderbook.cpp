#include "orderbook.h"
#include "thememanager.h"

#include <QPainter>

OrderBook::OrderBook(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(300);
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] { update(); });
}

void OrderBook::setQuote(const Quote &q)
{
    m_q = q;
    m_valid = q.valid;
    update();
}

void OrderBook::clearQuote()
{
    m_valid = false;
    update();
}

void OrderBook::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    auto *tm = ThemeManager::instance();

    if (!m_valid) {
        p.setPen(tm->faint());
        p.drawText(rect(), Qt::AlignCenter, "加载盘口数据...");
        return;
    }

    long maxV = 1;
    for (int i = 0; i < 5; ++i)
        maxV = std::max(maxV, std::max(m_q.bidV[i], m_q.askV[i]));

    const int rowH = 23, padX = 4;
    const int w = width() - 2 * padX;
    int y = 8;
    p.setFont(QFont(font().family(), 10));

    auto drawRow = [&](const QString &label, double price, long vol, bool isBid) {
        const QRect row(padX, y, w, rowH - 3);
        const int barW = int(w * double(vol) / maxV * 0.72);
        QColor barCol = isBid ? tm->brand1() : tm->up();
        barCol.setAlpha(tm->isDark() ? 36 : 28);
        p.setPen(Qt::NoPen);
        p.setBrush(barCol);
        p.drawRoundedRect(QRect(row.right() - barW, row.top(), barW, row.height()), 5, 5);

        p.setPen(tm->muted());
        p.drawText(row.adjusted(8, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, label);
        p.setPen(price >= m_q.preClose ? tm->up() : tm->down());
        QFont f = font(); f.setPointSize(10); f.setBold(true); p.setFont(f);
        p.drawText(row, Qt::AlignVCenter | Qt::AlignHCenter, QString::number(price, 'f', 2));
        p.setPen(tm->text());
        p.drawText(row.adjusted(0, 0, -10, 0), Qt::AlignVCenter | Qt::AlignRight, QString::number(vol) + " 手");
        p.setFont(QFont(font().family(), 10));
        y += rowH;
    };

    for (int i = 4; i >= 0; --i)
        drawRow(QString("卖%1").arg(5 - i), m_q.askP[i], m_q.askV[i], false);

    // 最新价条
    const QRect bar(padX, y, w, 26);
    p.setPen(Qt::NoPen);
    p.setBrush(tm->panelAlt());
    p.drawRoundedRect(bar, 6, 6);
    p.setPen(tm->text());
    QFont f = font(); f.setBold(true); p.setFont(f);
    p.drawText(bar, Qt::AlignCenter, QString("最新 %1").arg(m_q.price, 0, 'f', 2));
    y += 32;

    for (int i = 0; i < 5; ++i)
        drawRow(QString("买%1").arg(i + 1), m_q.bidP[i], m_q.bidV[i], true);
}
