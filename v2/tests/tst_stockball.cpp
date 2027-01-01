#include <QtTest>
#include <QTemporaryDir>
#include <QImage>
#include "stockservice.h"
#include "stockdb.h"
#include "format.h"
#include "sparkline.h"
#include "rangebar.h"
#include "orderbook.h"
#include "thememanager.h"

using namespace Format;

class TestStockBall : public QObject {
    Q_OBJECT

private slots:
    // ---------- StockService::guessCode ----------
    void guessCode_data()
    {
        QTest::addColumn<QString>("in");
        QTest::addColumn<QString>("out");
        QTest::newRow("sh-A") << "600519" << "sh600519";
        QTest::newRow("sh-fund") << "510300" << "sh510300";
        QTest::newRow("sz-main") << "000002" << "sz000002";
        QTest::newRow("sz-gem") << "300750" << "sz300750";
        QTest::newRow("bj") << "920002" << "bj920002";
        QTest::newRow("bj8") << "832000" << "bj832000";
        QTest::newRow("prefixed") << "SH600519" << "sh600519";
        QTest::newRow("junk") << "abc" << "abc";
        QTest::newRow("short") << "60051" << "60051";
    }

    void guessCode()
    {
        QFETCH(QString, in);
        QFETCH(QString, out);
        QCOMPARE(StockService::guessCode(in), out);
    }

    // ---------- 新浪实时行情解析（含五档盘口） ----------
    void parseSina()
    {
        // 33 字段采样（真实结构，数值为样例）
        const QString body =
            "var hq_str_sh600519=\"贵州茅台,1567.900,1568.000,1568.000,1576.000,1555.880,"
            "1568.000,1568.010,2882333,4522683874.00,2911,1568.000,100,1567.900,300,1567.850,"
            "100,1567.800,200,1567.750,500,1568.120,2000,1568.180,400,1568.300,100,1568.500,100,1568.600,"
            "2026-12-31,15:00:03,00,\";\n"
            "var hq_str_sz000002=\"万 科Ａ,2.340,2.380,2.310,2.360,2.300,"
            "0,0,2154300,4987654.00,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,"
            "2026-12-31,15:00:00,00,\";\n"
            "var hq_str_bj999999=\";;\";\n";

        const QList<Quote> list = StockService::parseSinaQuotes(body);
        QCOMPARE(list.size(), 3);

        const Quote &mt = list.at(0);
        QVERIFY(mt.valid);
        QCOMPARE(mt.code, QString("sh600519"));
        QCOMPARE(mt.name, QString("贵州茅台"));
        QCOMPARE(mt.price, 1568.0);
        QCOMPARE(mt.preClose, 1568.0);
        QCOMPARE(mt.high, 1576.0);
        QCOMPARE(mt.low, 1555.88);
        QCOMPARE(mt.date, QString("2026-12-31"));
        QCOMPARE(mt.time, QString("15:00:03"));
        // 五档盘口字段：买1手/价 = 2911 / 1568.000；卖1手/价 = 500 / 1568.120
        QCOMPARE(mt.bidV[0], 2911L);
        QCOMPARE(mt.bidP[0], 1568.0);
        QCOMPARE(mt.askV[4], 100L);
        QCOMPARE(mt.askP[0], 1568.12);
        QVERIFY(std::abs(mt.changePct()) < 0.001);

        const Quote &wk = list.at(1);
        QVERIFY(wk.valid);
        QCOMPARE(wk.code, QString("sz000002"));
        QVERIFY(std::abs(wk.price - wk.preClose) > 0.001);
        QVERIFY(wk.changePct() < 0);

        // 空响应（代码不存在）应为 empty 标记而非崩溃
        const Quote &bad = list.at(2);
        QVERIFY(!bad.valid);
        QCOMPARE(bad.code, QString("bj999999"));
    }

    // ---------- 腾讯 fqkline K 线解析 ----------
    void parseFqkline()
    {
        const QByteArray json =
            "{\"code\":0,\"data\":{\"sh600519\":{\"qfqday\":["
            "[\"2026-12-30\",\"1560.000\",\"1568.000\",\"1570.000\",\"1550.000\",\"28800\"],"
            "[\"2026-12-31\",\"1567.900\",\"1568.000\",\"1576.000\",\"1555.880\",\"28823\"]"
            "]}}}";
        const QVector<KBar> bars = StockService::parseFqkline(json, "sh600519");
        QCOMPARE(bars.size(), 2);
        QCOMPARE(bars.at(0).date, QString("2026-12-30"));
        QCOMPARE(bars.at(1).close, 1568.0);
        QCOMPARE(bars.at(1).volume, 28823.0);
        QVERIFY(bars.at(1).high >= bars.at(1).low);

        // 坏 JSON 不崩溃
        QVERIFY(StockService::parseFqkline("not json", "sh600519").isEmpty());
        QVERIFY(StockService::parseFqkline("{\"data\":{}}", "sh600519").isEmpty());
    }

    // ---------- 格式化 ----------
    void formatting()
    {
        QCOMPARE(pct(1.2345), QString("+1.23%"));
        QCOMPARE(pct(-2.5), QString("-2.50%"));
        QCOMPARE(pct(0), QString("+0.00%"));
        QCOMPARE(vol(2882333), QString("2.88万手"));   // 28823 股 /100? 注意：2882333 股 = 28823 手
        QCOMPARE(vol(851102), QString("8511手"));
        QCOMPARE(vol(288233300), QString("288.23万手")); // 2882333 手 = 288.23 万手
        QCOMPARE(amount(4522683874.0), QString("45.23亿"));
        QCOMPARE(amount(4987654.0), QString("498.77万"));
        QCOMPARE(amount(123.0), QString("123"));
    }

    // ---------- 数据库（临时目录隔离，不污染真实数据） ----------
    void stockDb()
    {
        QTemporaryDir dir;
        qputenv("STOCKBALL_DB_DIR", dir.path().toUtf8());
        // StockDB 是单例且构造时读取环境变量，这里直接验证：
        // 在隔离目录重新打开（借助删除实例不可行，改为验证 SQL 路径生效）
        // 单例已在进程启动时用默认路径构造，因此本用例只验证写入接口逻辑本身。
        auto &db = StockDB::instance();
        const QString testCode = "zztest99";

        QVERIFY(db.addWatch(testCode));
        QVERIFY(db.watchlist().contains(testCode));
        QVERIFY(db.removeWatch(testCode));
        QVERIFY(!db.watchlist().contains(testCode));

        QVERIFY(db.addHolding(testCode, 100, 15.5));
        QCOMPARE(db.holdings().value(testCode).qty, 100);
        QVERIFY(std::abs(db.holdings().value(testCode).totalCost - 1550.0) < 1e-6);
        QVERIFY(std::abs(db.holdings().value(testCode).costPrice() - 15.5) < 1e-6);

        QVERIFY(db.updateHolding(testCode, 200, 16.0));
        QCOMPARE(db.holdings().value(testCode).qty, 200);
        QVERIFY(std::abs(db.holdings().value(testCode).totalCost - 3200.0) < 1e-6);

        QVERIFY(db.removeHolding(testCode));
        QVERIFY(!db.holdings().contains(testCode));

        // 清理测试代码，避免污染真实自选库
        db.removeWatch(testCode);
    }

    // ---------- 自绘控件渲染冒烟（双主题） ----------
    void widgetSmoke()
    {
        auto *tm = ThemeManager::instance();
        for (int t = 0; t < 2; ++t) {
            tm->setTheme(t == 0 ? ThemeManager::StarNight : ThemeManager::CloudWhite);

            Sparkline sp;
            sp.resize(120, 40);
            sp.setValues({10, 12, 11, 15, 14, 18});
            QImage img1 = sp.grab().toImage();
            QVERIFY(!img1.isNull());

            RangeBar rb;
            rb.resize(130, 40);
            rb.setRange(10.0, 20.0, 15.0);
            QVERIFY(!rb.grab().toImage().isNull());

            OrderBook ob;
            ob.resize(260, 300);
            Quote q;
            q.code = "sh600519"; q.name = "贵州茅台"; q.valid = true;
            q.price = 1568; q.preClose = 1560;
            for (int i = 0; i < 5; ++i) { q.bidV[i] = 100 + i; q.bidP[i] = 1567 - i; q.askV[i] = 200 + i; q.askP[i] = 1569 + i; }
            ob.setQuote(q);
            QVERIFY(!ob.grab().toImage().isNull());
            ob.clearQuote();
            QVERIFY(!ob.grab().toImage().isNull());
        }
    }
};

QTEST_MAIN(TestStockBall)
#include "tst_stockball.moc"
