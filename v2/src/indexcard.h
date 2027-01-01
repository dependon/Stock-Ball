#pragma once

#include <QFrame>
#include <QLabel>
#include <QString>
#include "sparkline.h"
#include "stockservice.h"

// 大盘指数卡片：名称+代码标签、大数字、涨跌幅胶囊、分时迷你走势
class IndexCardWidget : public QFrame {
    Q_OBJECT
public:
    explicit IndexCardWidget(const QString &code, const QString &title, QWidget *parent = nullptr);
    void setQuote(const Quote &q, const QVector<double> &minutePts = {});
    void setMinute(const QVector<double> &pts);
    QString code() const { return m_code; }

protected:
    void resizeEvent(QResizeEvent *) override;

private:
    QString m_code;
    QLabel *m_name = nullptr;
    QLabel *m_price = nullptr;
    QLabel *m_chg = nullptr;
    Sparkline *m_spark = nullptr;
    QVector<double> m_pts;
    double m_pre = 0;
    Quote m_lastQ;
    bool m_hasQ = false;
};
