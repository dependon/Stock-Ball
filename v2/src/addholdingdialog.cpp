#include "addholdingdialog.h"
#include "stockservice.h"

#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFormLayout>

AddHoldingDialog::AddHoldingDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("新增持仓");
    setMinimumWidth(400);

    m_code = new QComboBox(this);
    m_code->setEditable(true);

    m_qty = new QSpinBox(this);
    m_qty->setRange(1, 100000000);
    m_qty->setSingleStep(100);
    m_qty->setValue(100);
    m_qty->setSuffix(" 股");

    auto *chipsRow = new QHBoxLayout;
    chipsRow->setContentsMargins(0, 6, 0, 0);
    chipsRow->setSpacing(8);
    for (int q : {100, 200, 500, 1000}) {
        auto *b = new QPushButton(QString::number(q) + " 股", this);
        b->setProperty("chip", true);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, q] {
            m_qty->setValue(q);
            updateTotal();
        });
        chipsRow->addWidget(b);
    }
    chipsRow->addStretch();

    m_price = new QDoubleSpinBox(this);
    m_price->setRange(0.01, 1000000);
    m_price->setDecimals(3);
    m_price->setPrefix("¥ ");

    auto *fillBtn = new QPushButton("填入现价", this);
    connect(fillBtn, &QPushButton::clicked, this, [this] {
        if (m_curPrice > 0)
            m_price->setValue(m_curPrice);
    });

    auto *qtyBox = new QWidget(this);
    auto *qtyLay = new QVBoxLayout(qtyBox);
    qtyLay->setContentsMargins(0, 0, 0, 0);
    qtyLay->setSpacing(6);
    qtyLay->addWidget(m_qty);
    qtyLay->addLayout(chipsRow);

    auto *priceBox = new QWidget(this);
    auto *priceLay = new QHBoxLayout(priceBox);
    priceLay->setContentsMargins(0, 0, 0, 0);
    priceLay->addWidget(m_price, 1);
    priceLay->addWidget(fillBtn);

    auto *form = new QFormLayout;
    form->setSpacing(10);
    form->addRow("股票代码", m_code);
    form->addRow("持股数量", qtyBox);
    form->addRow("每股成本", priceBox);

    m_total = new QLabel(this);
    m_total->setStyleSheet(QString("font-size:14px; font-weight:700; padding:10px 12px; border-radius:10px; background:rgba(91,140,255,26);"));

    auto *cancel = new QPushButton("取 消", this);
    auto *ok = new QPushButton("保存持仓", this);
    ok->setProperty("primary", true);
    ok->setDefault(true);
    ok->setMinimumWidth(110);
    cancel->setMinimumWidth(80);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);

    connect(m_qty, QOverload<int>::of(&QSpinBox::valueChanged), this, [this] { updateTotal(); });
    connect(m_price, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this] { updateTotal(); });

    auto *btnRow = new QHBoxLayout;
    btnRow->addStretch();
    btnRow->addWidget(cancel);
    btnRow->addWidget(ok);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(22, 20, 22, 20);
    lay->setSpacing(14);

    auto *title = new QLabel("填写持仓信息", this);
    title->setProperty("cardTitle", true);
    lay->addWidget(title);

    lay->addLayout(form);
    lay->addWidget(m_total);
    lay->addLayout(btnRow);

    updateTotal();
}

void AddHoldingDialog::prefillPrice(double p)
{
    m_curPrice = p;
    m_price->setValue(p);
    updateTotal();
}

void AddHoldingDialog::updateTotal()
{
    m_total->setText(QString("预估投入总成本    ¥ %1").arg(m_qty->value() * m_price->value(), 0, 'f', 2));
}

void AddHoldingDialog::setCodes(const QStringList &codes, const QString &selected)
{
    m_code->clear();
    m_code->addItems(codes);
    m_code->setEnabled(true);
    setWindowTitle("新增持仓");
    if (!selected.isEmpty())
        m_code->setCurrentText(selected);
}

void AddHoldingDialog::setForEdit(const QString &code, int qty, double price)
{
    setWindowTitle("编辑持仓");
    m_code->setCurrentText(code);
    m_code->setEnabled(false);
    m_qty->setValue(qty);
    m_price->setValue(price);
    m_curPrice = price;
    updateTotal();
}

QString AddHoldingDialog::code() const
{
    return StockService::guessCode(m_code->currentText().trimmed());
}

int AddHoldingDialog::qty() const
{
    return m_qty->value();
}

double AddHoldingDialog::price() const
{
    return m_price->value();
}
