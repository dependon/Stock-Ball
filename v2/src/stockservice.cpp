#include "stockservice.h"

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QStringDecoder>
#include <QSslSocket>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

StockService *StockService::instance()
{
    static StockService svc;
    return &svc;
}

StockService::StockService(QObject *parent)
    : QObject(parent)
{
    m_mgr = new QNetworkAccessManager(this);
}

QString StockService::decodeGbk(const QByteArray &data)
{
#ifdef Q_OS_WIN
    // Windows 官方 Qt 构建不带 ICU，用系统 API 解 GBK(936) 最可靠
    const int len = MultiByteToWideChar(936, 0, data.data(), int(data.size()), nullptr, 0);
    if (len <= 0)
        return QString::fromLocal8Bit(data);
    std::wstring w(len, L'\0');
    MultiByteToWideChar(936, 0, data.data(), int(data.size()), w.data(), len);
    return QString::fromStdWString(w);
#else
    QStringDecoder dec("GBK");
    if (dec.isValid())
        return dec.decode(data);
    return QString::fromLocal8Bit(data);
#endif
}

QString StockService::httpBase()
{
    return QSslSocket::supportsSsl() ? "https://" : "http://";
}

QString StockService::guessCode(const QString &raw)
{
    QString s = raw.trimmed().toLower();
    if (s.startsWith("sh") || s.startsWith("sz") || s.startsWith("bj"))
        return s;
    if (s.size() != 6 || !s.at(0).isDigit())
        return s;
    const QChar c = s.at(0);
    if (c == '4' || c == '8' || s.startsWith("92"))
        return "bj" + s;         // 北交所（含 920 开头）
    if (c == '6' || c == '5' || c == '9')
        return "sh" + s;         // 沪市 A 股 / 基金 / B股
    if (c == '0' || c == '1' || c == '2' || c == '3')
        return "sz" + s;         // 深市 A 股 / 基金 / B股 / 创业板
    return s;
}

// ---------------- 实时行情（新浪，支持批量，GBK） ----------------

QList<Quote> StockService::parseSinaQuotes(const QString &decodedBody)
{
    QList<Quote> quotes;
    const QStringList items = decodedBody.split(';', Qt::SkipEmptyParts);
    for (QString item : items) {
        item = item.trimmed();
        const int eq = item.indexOf('=');
        if (eq <= 0)
            continue;
        const QString var = item.left(eq);              // var hq_str_sh600519
        const QString code = var.mid(var.lastIndexOf('_') + 1);
        QString body = item.mid(eq + 1).trimmed();
        body.remove('"');
        const QStringList f = body.split(',');
        Quote q;
        q.code = code;
        if (f.size() < 32 || f.at(0).isEmpty()) {
            q.empty = (f.isEmpty() || f.at(0).isEmpty());
            q.valid = false;
            quotes << q;
            continue;
        }
        q.name       = f.at(0);
        q.open       = f.at(1).toDouble();
        q.preClose   = f.at(2).toDouble();
        q.price      = f.at(3).toDouble();
        q.high       = f.at(4).toDouble();
        q.low        = f.at(5).toDouble();
        q.volume     = f.at(8).toDouble();
        q.amount     = f.at(9).toDouble();
        q.date       = f.at(30);
        q.time       = f.at(31);
        if (f.size() > 29) {
            for (int i = 0; i < 5; ++i) {
                q.bidV[i] = f.at(10 + i * 2).toLong();
                q.bidP[i] = f.at(11 + i * 2).toDouble();
                q.askV[i] = f.at(20 + i * 2).toLong();
                q.askP[i] = f.at(21 + i * 2).toDouble();
            }
        }
        q.valid = !q.name.isEmpty();
        quotes << q;
    }
    return quotes;
}

QVector<KBar> StockService::parseFqkline(const QByteArray &json, const QString &code)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return {};
    const QJsonObject node = doc.object().value("data").toObject().value(code).toObject();
    QJsonArray arr = node.value("qfqday").toArray();
    if (arr.isEmpty())
        arr = node.value("day").toArray();
    QVector<KBar> bars;
    for (const QJsonValue &v : arr) {
        const QJsonArray row = v.toArray();
        if (row.size() < 6)
            continue;
        KBar b;
        b.date   = row.at(0).toString();
        b.open   = row.at(1).toString().toDouble();
        b.close  = row.at(2).toString().toDouble();
        b.high   = row.at(3).toString().toDouble();
        b.low    = row.at(4).toString().toDouble();
        b.volume = row.at(5).toString().toDouble();
        if (!b.date.isEmpty())
            bars << b;
    }
    return bars;
}

void StockService::fetchQuotes(const QStringList &codes)
{
    if (codes.isEmpty())
        return;
    QUrl url(httpBase() + "hq.sinajs.cn/list=" + codes.join(','));
    QNetworkRequest req(url);
    req.setRawHeader("Referer", "https://finance.sina.com.cn");

    auto *reply = m_mgr->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit requestFailed("实时行情请求失败: " + reply->errorString());
            return;
        }
        const QList<Quote> quotes = parseSinaQuotes(decodeGbk(reply->readAll()));
        if (!quotes.isEmpty())
            emit quotesUpdated(quotes);
    });
    connect(reply, &QNetworkReply::errorOccurred, this, [this, reply](QNetworkReply::NetworkError) {
        emit requestFailed("实时行情请求失败: " + reply->errorString());
    });
}

// ---------------- 分时（腾讯） ----------------

void StockService::fetchMinute(const QString &code)
{
    QUrl url(httpBase() + "web.ifzq.gtimg.cn/appstock/app/minute/query?code=" + code);
    QNetworkRequest req(url);
    req.setRawHeader("Referer", "https://gu.qq.com/");

    auto *reply = m_mgr->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, code] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit requestFailed("分时请求失败: " + reply->errorString());
            return;
        }
        QJsonParseError perr;
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll(), &perr);
        if (perr.error != QJsonParseError::NoError || !doc.isObject())
            return;
        const QJsonObject data = doc.object().value("data").toObject();
        const QJsonObject node = data.value(code).toObject();
        const QJsonObject d = node.value("data").toObject();
        const QJsonArray arr = d.value("data").toArray();

        MinuteData md;
        md.code = code;
        md.date = d.value("date").toString();
        for (const QJsonValue &v : arr) {
            // "0930 2.34 26009 6086106.00" -> 时间 价格
            const QStringList parts = v.toString().split(' ');
            if (parts.size() >= 2)
                md.prices << parts.at(1).toDouble();
        }
        // 昨收在 qt 块中，第 4 个字段
        const QJsonArray qt = node.value("qt").toObject().value(code).toArray();
        if (qt.size() > 4)
            md.preClose = qt.at(4).toString().toDouble();
        md.valid = !md.prices.isEmpty();
        if (md.valid)
            emit minuteUpdated(md);
    });
    connect(reply, &QNetworkReply::errorOccurred, this, [this, reply](QNetworkReply::NetworkError) {
        emit requestFailed("分时请求失败: " + reply->errorString());
    });
}

// ---------------- K 线（腾讯，前复权，日/周/月） ----------------

void StockService::fetchKline(const QString &code, const QString &period, int count)
{
    // param=代码,周期,开始,结束,数量,复权  例: sz000002,day,,,180,qfq
    const QString urlStr = httpBase()
            + "web.ifzq.gtimg.cn/appstock/app/fqkline/get?param="
            + code + ',' + period + ",,," + QString::number(count) + ",qfq";
    QNetworkRequest req{QUrl(urlStr)};
    req.setRawHeader("Referer", "https://gu.qq.com/");

    auto *reply = m_mgr->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, code, period] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit requestFailed("K线请求失败: " + reply->errorString());
            return;
        }
        // 周K/月K 的键名不同（qfqweek/qfqmonth），直接探测
        QByteArray body = reply->readAll();
        QVector<KBar> bars = parseFqkline(body, code);
        if (period != "day") {
            const QJsonDocument doc = QJsonDocument::fromJson(body);
            const QJsonObject node = doc.object().value("data").toObject().value(code).toObject();
            QJsonArray arr = node.value("qfq" + period).toArray();
            if (arr.isEmpty())
                arr = node.value(period).toArray();
            bars.clear();
            for (const QJsonValue &v : arr) {
                const QJsonArray row = v.toArray();
                if (row.size() < 6)
                    continue;
                KBar b;
                b.date   = row.at(0).toString();
                b.open   = row.at(1).toString().toDouble();
                b.close  = row.at(2).toString().toDouble();
                b.high   = row.at(3).toString().toDouble();
                b.low    = row.at(4).toString().toDouble();
                b.volume = row.at(5).toString().toDouble();
                if (!b.date.isEmpty())
                    bars << b;
            }
        }
        if (!bars.isEmpty())
            emit klineUpdated(code, period, bars);
    });
    connect(reply, &QNetworkReply::errorOccurred, this, [this, reply](QNetworkReply::NetworkError) {
        emit requestFailed("K线请求失败: " + reply->errorString());
    });
}

// ---------------- 自选列近期收盘价（独立信号，不干扰 K 线图） ----------------

void StockService::fetchSparkline(const QString &code)
{
    const QString urlStr = httpBase()
            + "web.ifzq.gtimg.cn/appstock/app/fqkline/get?param="
            + code + ",day,,,20,qfq";
    QNetworkRequest req{QUrl(urlStr)};
    req.setRawHeader("Referer", "https://gu.qq.com/");

    auto *reply = m_mgr->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, code] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            return;
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        const QJsonObject node = doc.object().value("data").toObject().value(code).toObject();
        QJsonArray arr = node.value("qfqday").toArray();
        if (arr.isEmpty())
            arr = node.value("day").toArray();
        QVector<double> closes;
        for (const QJsonValue &v : arr) {
            const QJsonArray row = v.toArray();
            if (row.size() >= 3)
                closes << row.at(2).toString().toDouble();
        }
        if (!closes.isEmpty())
            emit sparklineUpdated(code, closes);
    });
}
