#include "indexcard.h"
#include "thememanager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QResizeEvent>

IndexCardWidget::IndexCardWidget(const QString &code, const QString &title, QWidget *parent)
    : QFrame(parent), m_code(code)
{
    setProperty("card", true);
    setMinimumSize(230, 118);
    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(18, 14, 18, 14);

    auto *left = new QVBoxLayout;
    auto *nameRow = new QHBoxLayout;
    m_name = new QLabel(title, this);
    m_name->setProperty("muted", true);
    auto *tag = new QLabel(code, this);
    tag->setProperty("tagLabel", true);
    m_name->setStyleSheet("font-size:13px;");
    nameRow->addWidget(m_name);
    nameRow->addWidget(tag);
    nameRow->addStretch();

    m_price = new QLabel("--", this);
    m_price->setProperty("bigPrice", true);

    m_chg = new QLabel("--", this);
    m_chg->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    left->addLayout(nameRow);
    left->addWidget(m_price);
    left->addWidget(m_chg, 0, Qt::AlignLeft);
    left->addStretch();

    m_spark = new Sparkline(this);
    m_spark->setMinimumWidth(96);
    m_spark->setMaximumWidth(140);

    lay->addLayout(left, 1);
    lay->addWidget(m_spark, 0, Qt::AlignBottom);

    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        if (m_hasQ)
            setQuote(m_lastQ, m_pts);
    });
}

void IndexCardWidget::setQuote(const Quote &q, const QVector<double> &minutePts)
{
    m_lastQ = q;
    m_hasQ = true;
    m_price->setText(QString::number(q.price, 'f', 2));
    const double pct = q.changePct();
    const QColor col = pct >= 0 ? ThemeManager::instance()->up() : ThemeManager::instance()->down();
    m_chg->setText(QString("%1%2%").arg(pct >= 0 ? "+" : "").arg(pct, 0, 'f', 2));
    m_chg->setStyleSheet(QString("color:%1; font-weight:700; font-size:13px; background:%2; padding:2px 9px; border-radius:7px;")
                         .arg(col.name(), pct >= 0 ? ThemeManager::instance()->upSoftBg() : ThemeManager::instance()->downSoftBg()));
    m_pre = q.preClose;
    if (!minutePts.isEmpty()) {
        m_pts = minutePts;
        m_spark->setValues(m_pts);
    }
}

void IndexCardWidget::setMinute(const QVector<double> &pts)
{
    m_pts = pts;
    m_spark->setValues(pts);
}

void IndexCardWidget::resizeEvent(QResizeEvent *e)
{
    QFrame::resizeEvent(e);
}
