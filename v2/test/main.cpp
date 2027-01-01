#include <QCoreApplication>
#include <QTimer>
#include <QDebug>
#include "../src/stockservice.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    auto *svc = StockService::instance();
    QObject::connect(svc, &StockService::quotesUpdated, [](const QList<Quote> &quotes) {
        for (const Quote &q : quotes)
            qDebug().noquote() << (q.valid ? "OK " : "BAD") << q.code
                << "|" << q.name << "| price:" << q.price
                << "| chg%:" << QString::number(q.changePct(), 'f', 2)
                << "|" << q.date << q.time;
        QCoreApplication::quit();
    });
    QObject::connect(svc, &StockService::requestFailed, [](const QString &w) {
        qDebug() << "FAIL:" << w;
        QCoreApplication::quit();
    });
    QTimer::singleShot(15000, []{ qDebug() << "TIMEOUT"; QCoreApplication::quit(); });
    svc->fetchQuotes({"sh000001", "sz399001", "sh600519", "sz000002"});
    return app.exec();
}
