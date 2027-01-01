#pragma once

#include <QDialog>
#include <QString>

class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
class QLabel;

// 新增/编辑持仓对话框（设计稿版：中文按钮、数量快捷筹码、实时总成本预览）
class AddHoldingDialog : public QDialog {
    Q_OBJECT
public:
    explicit AddHoldingDialog(QWidget *parent = nullptr);
    void setCodes(const QStringList &codes, const QString &selected = QString());
    void setForEdit(const QString &code, int qty, double price);
    void prefillPrice(double p);

    QString code() const;
    int qty() const;
    double price() const;

private:
    void updateTotal();

    QComboBox *m_code = nullptr;
    QSpinBox *m_qty = nullptr;
    QDoubleSpinBox *m_price = nullptr;
    QLabel *m_total = nullptr;
    double m_curPrice = 0;
};
