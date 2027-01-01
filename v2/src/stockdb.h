#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>

struct Holding {
    QString code;
    double totalCost = 0;   // 持仓总成本
    int qty = 0;            // 持股数量
    double costPrice() const { return qty > 0 ? totalCost / qty : 0; }
};

// 本地数据层：沿用旧版 Stock-Ball 的 sqlite 库（~/.config/findfish-stockball/stockball.db）
// 表结构完全兼容：myData(code)、haveData(code, money=总成本, number=股数)
class StockDB : public QObject {
    Q_OBJECT
public:
    static StockDB &instance();

    QStringList watchlist() const;
    QMap<QString, Holding> holdings() const;

    bool addWatch(const QString &code);
    bool removeWatch(const QString &code);

    bool addHolding(const QString &code, int qty, double price);
    bool updateHolding(const QString &code, int qty, double price);
    bool removeHolding(const QString &code);

private:
    explicit StockDB();
    bool execSql(const QString &sql);
    bool execPrepared(const QString &sql, const QVariantList &binds);

    QMap<QString, Holding> m_holdings;
};
