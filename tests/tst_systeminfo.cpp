// WinSystemInfo 的煙霧測試（僅 Windows，連到真實系統讀數，不用假資料）。
//
//   建立 WinSystemInfo -> sample() 第一次 -> 等 1.1 秒 -> sample() 第二次 -> 檢查範圍
//
//   第一次：速率類（cpu、down）必為 0，因為還沒有上次的基準。
//   第二次：各欄位落在合理範圍（百分比 0..100、GB 不為負、已用不超過總量）。
//   溫度欄位目前不讀取，兩次都必須是空值。
#include <QtTest>

#include "WinSystemInfo.h"

class TestSystemInfo : public QObject {
    Q_OBJECT

private slots:
    void infoReadsThisPc() {
        WinSystemInfo sys;
        const PcInfo info = sys.info();
        qDebug() << "name" << info.name << "cpu" << info.cpu << "gpu" << info.gpu << "os" << info.os;
        QVERIFY(!info.name.isEmpty());
        QVERIFY(!info.cpu.isEmpty());
        QVERIFY(info.os.startsWith(QStringLiteral("Windows")));
        // GPU 名稱在沒有顯示裝置的環境（CI、遠端）可能是空的，只印出不檢查
    }

    void smokeTest() {
        WinSystemInfo info;

        const SystemSample first = info.sample();
        QCOMPARE(first.cpu, 0.0);
        QCOMPARE(first.down, 0.0);

        QTest::qWait(1100);
        const SystemSample s = info.sample();

        qDebug() << "cpu" << s.cpu << "gpu" << s.gpu
                 << "ramUsedGB" << s.ramUsedGB << "ramTotalGB" << s.ramTotalGB
                 << "diskUsedGB" << s.diskUsedGB << "diskTotalGB" << s.diskTotalGB
                 << "down" << s.down << "up" << s.up;

        QVERIFY(s.cpu >= 0.0 && s.cpu <= 100.0);
        QVERIFY(s.gpu >= 0.0 && s.gpu <= 100.0);
        QVERIFY(s.ramTotalGB > 0.0);
        QVERIFY(s.ramUsedGB >= 0.0 && s.ramUsedGB <= s.ramTotalGB);
        QVERIFY(s.diskTotalGB > 0.0);
        QVERIFY(s.diskUsedGB >= 0.0 && s.diskUsedGB <= s.diskTotalGB);
        QVERIFY(s.down >= 0.0);
        QVERIFY(s.up >= 0.0);
        QVERIFY(!s.cpuTemp.has_value());
        QVERIFY(!s.gpuTemp.has_value());
    }
};

QTEST_GUILESS_MAIN(TestSystemInfo)
#include "tst_systeminfo.moc"
