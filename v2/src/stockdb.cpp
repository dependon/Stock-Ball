#include "stockdb.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QFile>
#include <QDir>
#include <QDebug>

namespace {
const QString kDir  = qEnvironmentVariable("STOCKBALL_DB_DIR",
        QDir::homePath() + "/.config/findfish-stockball");
const QString kPath = kDir + "/stockball.db";
}

StockDB &StockDB::instance()
{
    static StockDB db;
    return db;
}

StockDB::StockDB()
{
    QDir().mkpath(kDir);
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", "stockball");
    db.setDatabaseName(kPath);
    if (!db.open()) {
        qWarning() << "StockDB: open failed:" << db.lastError().text();
        return;
    }
    QSqlQuery q(db);
    q.exec("CREATE TABLE IF NOT EXISTS myData(code TEXT PRIMARY KEY)");
    q.exec("CREATE TABLE IF NOT EXISTS haveData(code TEXT PRIMARY KEY, money TEXT, number INTEGER)");

    QSqlQuery r(db);
    r.exec("SELECT code, money, number FROM haveData");
    while (r.next()) {
        Holding h;
        h.code      = r.value(0).toString();
        h.totalCost = r.value(1).toDouble();
        h.qty       = r.value(2).toInt();
        m_holdings.insert(h.code, h);
    }
}

bool StockDB::execSql(const QString &sql)
{
    QSqlQuery q(QSqlDatabase::database("stockball"));
    if (!q.exec(sql)) {
        qWarning() << "StockDB:" << q.lastError().text() << "sql:" << sql;
        return false;
    }
    return true;
}

bool StockDB::execPrepared(const QString &sql, const QVariantList &binds)
{
    QSqlQuery q(QSqlDatabase::database("stockball"));
    q.prepare(sql);
    for (const QVariant &v : binds)
        q.addBindValue(v);
    if (!q.exec()) {
        qWarning() << "StockDB:" << q.lastError().text() << "sql:" << sql;
        return false;
    }
    return true;
}

QStringList StockDB::watchlist() const
{
    QStringList list;
    QSqlQuery q(QSqlDatabase::database("stockball"));
    q.exec("SELECT code FROM myData");
    while (q.next())
        list << q.value(0).toString();
    return list;
}

QMap<QString, Holding> StockDB::holdings() const
{
    return m_holdings;
}

bool StockDB::addWatch(const QString &code)
{
    return execPrepared("INSERT OR IGNORE INTO myData(code) VALUES(?)", {code});
}

bool StockDB::removeWatch(const QString &code)
{
    return execPrepared("DELETE FROM myData WHERE code=?", {code});
}

bool StockDB::addHolding(const QString &code, int qty, double price)
{
    if (!execPrepared("INSERT OR REPLACE INTO haveData(code, money, number) VALUES(?,?,?)",
                      {code, QString::number(qty * price), qty}))
        return false;
    Holding h;
    h.code = code;
    h.totalCost = qty * price;
    h.qty = qty;
    m_holdings.insert(code, h);
    return true;
}

bool StockDB::updateHolding(const QString &code, int qty, double price)
{
    if (!execPrepared("UPDATE haveData SET money=?, number=? WHERE code=?",
                      {QString::number(qty * price), qty, code}))
        return false;
    Holding h = m_holdings.value(code);
    h.totalCost = qty * price;
    h.qty = qty;
    m_holdings.insert(code, h);
    return true;
}

bool StockDB::removeHolding(const QString &code)
{
    if (!execPrepared("DELETE FROM haveData WHERE code=?", {code}))
        return false;
    m_holdings.remove(code);
    return true;
}
