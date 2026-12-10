// AgentClient 對行程內假伺服器的測試。
//
//   每個案例：開假伺服器 -> AgentClient::open -> 等狀態變化 -> 檢查雙方看到的內容
//   涵蓋：握手、status 欄位、錯 token 不重試、錯 token 的新連線不影響已上線的客戶端、
//         斷線重連、伺服器晚啟動、沒有 hello.ack、close
#include <QJsonObject>
#include <QtTest>

#include "AgentClient.h"
#include "FakeAgentServer.h"

using State = AgentClient::State;

namespace {
const QString kToken = QStringLiteral("dev-token-1234");
const AgentTiming kFast{300, 100, 1000, 10};   // 退避縮成 5 / 10 / 20 / 50 ms

QUrl urlFor(quint16 port) { return QUrl(QStringLiteral("ws://127.0.0.1:%1/ws/agent").arg(port)); }
}  // namespace

class TestAgentClient : public QObject {
    Q_OBJECT

private slots:
    void handshakeGoesOnline() {
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        AgentClient client(nullptr, kFast);
        client.open(urlFor(server.port()), kToken);
        QTRY_COMPARE(client.state(), State::Online);
        QCOMPARE(client.error(), QString());
        const QJsonObject hello = server.received().value(0);
        QCOMPARE(hello.value("type").toString(), QStringLiteral("hello"));
        QCOMPARE(hello.value("proto").toInt(), 1);
        QCOMPARE(hello.value("client").toString(), QStringLiteral("riserbot-desktop"));
        QCOMPARE(hello.value("token").toString(), kToken);
    }

    void statusCarriesAllFieldsAndNullTemperatures() {
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        AgentClient client(nullptr, kFast);
        client.open(urlFor(server.port()), kToken);
        QTRY_COMPARE(client.state(), State::Online);
        SystemSample s;
        s.cpu = 12.5; s.gpu = 3; s.ramUsedGB = 8; s.ramTotalGB = 32;
        s.diskUsedGB = 100; s.diskTotalGB = 931.5; s.down = 1.25; s.up = 0.5;
        s.gpuTemp = 55;
        client.sendStatus(s);
        QTRY_COMPARE(server.received().size(), 2);
        const QJsonObject m = server.received().at(1);
        QCOMPARE(m.keys().size(), 11);
        QCOMPARE(m.value("type").toString(), QStringLiteral("status"));
        QCOMPARE(m.value("cpu").toDouble(), 12.5);
        QCOMPARE(m.value("diskTotalGB").toDouble(), 931.5);
        QCOMPARE(m.value("up").toDouble(), 0.5);
        QVERIFY(m.value("cpuTemp").isNull());
        QCOMPARE(m.value("gpuTemp").toInt(), 55);
    }

    void infoIsSentAfterEveryHandshake() {
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        AgentClient client(nullptr, kFast);
        PcInfo info;
        info.name = QStringLiteral("DESKTOP-RISER");
        info.cpu = QStringLiteral("  AMD\tRyzen 7 5800X ");   // 控制字元與頭尾空白要清掉
        info.gpu = QString(200, QLatin1Char('g'));            // 超過上限要截斷
        client.setPcInfo(info);
        client.open(urlFor(server.port()), kToken);
        QTRY_COMPARE(server.received().size(), 2);
        const QJsonObject m = server.received().at(1);
        QCOMPARE(m.keys().size(), 5);
        QCOMPARE(m.value("type").toString(), QStringLiteral("info"));
        QCOMPARE(m.value("name").toString(), QStringLiteral("DESKTOP-RISER"));
        QCOMPARE(m.value("cpu").toString(), QStringLiteral("AMD Ryzen 7 5800X"));
        QCOMPARE(m.value("gpu").toString().size(), 120);
        QCOMPARE(m.value("os").toString(), QString());

        server.dropClient();   // 重連後要再送一次
        QTRY_COMPARE(server.received().size(), 4);
        QCOMPARE(server.received().at(3).value("type").toString(), QStringLiteral("info"));
    }

    void statusIsDroppedWhileNotOnline() {
        AgentClient client(nullptr, kFast);
        client.sendStatus({});   // 不應當掉
        QCOMPARE(client.state(), State::Idle);
    }

    void wrongTokenStopsRetrying() {
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        AgentClient client(nullptr, kFast);
        client.open(urlFor(server.port()), QStringLiteral("not-the-token"));
        QTRY_COMPARE(client.error(), QStringLiteral("auth_failed"));
        QCOMPARE(client.state(), State::Idle);
        QTest::qWait(300);
        QCOMPARE(server.connections(), 1);
    }

    void wrongTokenClientDoesNotDisconnectOnlineClient() {
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        AgentClient good(nullptr, kFast);
        good.open(urlFor(server.port()), kToken);
        QTRY_COMPARE(good.state(), State::Online);

        AgentClient bad(nullptr, kFast);
        bad.open(urlFor(server.port()), QStringLiteral("wrong-token-1234"));
        QTRY_COMPARE(bad.error(), QStringLiteral("auth_failed"));
        QTest::qWait(300);

        // 已上線的客戶端不應被斷開：狀態仍是 Online，且仍可送出 status。
        QCOMPARE(good.state(), State::Online);
        QCOMPARE(server.connections(), 2);
        SystemSample s;
        s.cpu = 1;
        good.sendStatus(s);
        QTRY_COMPARE(server.received().size(), 3);
        QCOMPARE(server.received().at(2).value("type").toString(), QStringLiteral("status"));
    }

    void reconnectsAfterDrop() {
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        AgentClient client(nullptr, kFast);
        client.open(urlFor(server.port()), kToken);
        QTRY_COMPARE(client.state(), State::Online);
        server.dropClient();
        QTRY_COMPARE(server.connections(), 2);
        QTRY_COMPARE(client.state(), State::Online);
    }

    void keepsRetryingUntilServerStarts() {
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        const quint16 port = server.port();
        server.stop();
        AgentClient client(nullptr, AgentTiming{3000, 100, 1000, 10});
        client.open(urlFor(port), kToken);
        QTRY_VERIFY_WITH_TIMEOUT(!client.error().isEmpty(), 10000);
        QCOMPARE(client.state(), State::Connecting);
        QVERIFY(server.listen(port));
        QTRY_COMPARE_WITH_TIMEOUT(client.state(), State::Online, 10000);
    }

    void retriesWhenHelloIsIgnored() {
        FakeAgentServer server(kToken);
        server.setMute(true);
        QVERIFY(server.listen());
        AgentClient client(nullptr, kFast);
        client.open(urlFor(server.port()), kToken);
        QTRY_VERIFY(server.connections() >= 2);
        QCOMPARE(client.error(), QStringLiteral("timeout"));
        QCOMPARE(client.state(), State::Connecting);
    }

    void trafficReportsBothDirectionsWithoutTheToken() {
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        AgentClient client(nullptr, kFast);
        QSignalSpy spy(&client, &AgentClient::traffic);
        client.open(urlFor(server.port()), kToken);
        QTRY_COMPARE(client.state(), State::Online);
        QVERIFY(spy.size() >= 2);
        QCOMPARE(spy.at(0).at(0).toBool(), true);    // hello 是送出
        QVERIFY(spy.at(0).at(1).toString().contains(QStringLiteral("\"hello\"")));
        QCOMPARE(spy.at(1).at(0).toBool(), false);   // hello.ack 是收到
        QVERIFY(spy.at(1).at(1).toString().contains(QStringLiteral("hello.ack")));
        for (const auto &call : spy) QVERIFY(!call.at(1).toString().contains(kToken));
        // 遮蔽只影響紀錄，伺服器收到的仍是真的 token
        QCOMPARE(server.received().value(0).value("token").toString(), kToken);
    }

    void closeStopsRetrying() {
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        AgentClient client(nullptr, kFast);
        client.open(urlFor(server.port()), kToken);
        QTRY_COMPARE(client.state(), State::Online);
        client.close();
        QCOMPARE(client.state(), State::Idle);
        QCOMPARE(client.error(), QString());
        QTest::qWait(300);
        QCOMPARE(server.connections(), 1);
    }
};

QTEST_GUILESS_MAIN(TestAgentClient)
#include "tst_agentclient.moc"
