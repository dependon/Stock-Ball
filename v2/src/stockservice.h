#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QNetworkAccessManager>

// 实时行情快照（新浪 hq.sinajs.cn）
struct Quote {
    QString code;      // sh600519 / sz000002 / bj920002
    QString name;
    double open = 0;
    double preClose = 0;
    double price = 0;
    double high = 0;
    double low = 0;
    double volume = 0; // 股
    double amount = 0; // 元
    QString date;
    QString time;
    bool valid = false;
    bool empty = false; // 接口返回了但内容为空（代码不存在）
    long bidV[5] = {0}, askV[5] = {0};   // 买1~5 / 卖1~5 挂单手数（新浪单位为手）
    double bidP[5] = {0}, askP[5] = {0}; // 买1~5 / 卖1~5 报价
    double change() const { return price - preClose; }
    double changePct() const { return preClose > 0 ? (price - preClose) / preClose * 100.0 : 0.0; }
};

// K 线单根柱
struct KBar {
    QString date;
    double open = 0, close = 0, high = 0, low = 0;
    double volume = 0; // 手
};

// 分时数据（腾讯 minute/query）
struct MinuteData {
    QString code;
    QString date;
    QVector<double> prices; // 全天分时价
    double preClose = 0;
    bool valid = false;
};

// 统一数据服务：
//   实时行情   -> https://hq.sinajs.cn (批量, GBK)
//   K 线       -> https://web.ifzq.gtimg.cn/appstock/app/fqkline/get (日/周/月, 前复权)
//   分时       -> https://web.ifzq.gtimg.cn/appstock/app/minute/query
class StockService : public QObject {
    Q_OBJECT
public:
    static StockService *instance();

    void fetchQuotes(const QStringList &codes);                       // 批量实时行情
    void fetchMinute(const QString &code);                            // 分时
    void fetchKline(const QString &code, const QString &period, int count); // period: day/week/month
    void fetchSparkline(const QString &code);                               // 近期收盘价序列（自选列迷你线）

    // 简易代码补全：600519 -> sh600519，000002 -> sz000002，8xx/4xx -> bj
    static QString guessCode(const QString &raw);

    // 纯解析函数（供单元测试直接验证）
    static QList<Quote> parseSinaQuotes(const QString &decodedBody);
    static QVector<KBar> parseFqkline(const QByteArray &json, const QString &code);

signals:
    void quotesUpdated(const QList<Quote> &quotes);
    void minuteUpdated(const MinuteData &data);
    void klineUpdated(const QString &code, const QString &period, const QVector<KBar> &bars);
    void sparklineUpdated(const QString &code, const QVector<double> &closes);
    void requestFailed(const QString &what);

private:
    explicit StockService(QObject *parent = nullptr);
    static QString decodeGbk(const QByteArray &data);
    static QString httpBase(); // 支持 SSL 时用 https，否则退回 http

    QNetworkAccessManager *m_mgr = nullptr;
};
