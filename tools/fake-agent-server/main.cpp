// 手動聯調用的假伺服器：`fake-agent-server [port] [token]`（預設 8000、dev-token-1234）。
//
//   讀參數 -> 監聽 127.0.0.1:port ──失敗──> 結束（1）
//                 |
//                 v
//   每收到一則訊息就印出一行（token 遮蔽），直到 Ctrl+C
#include <QCoreApplication>
#include <QJsonDocument>
#include <QTextStream>

#include "FakeAgentServer.h"

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    const quint16 port = args.size() > 1 ? args.at(1).toUShort() : 8000;
    const QString token = args.size() > 2 ? args.at(2) : QStringLiteral("dev-token-1234");

    QTextStream out(stdout);
    FakeAgentServer server(token);
    if (!server.listen(port)) {
        out << "cannot listen on port " << port << Qt::endl;
        return 1;
    }
    QObject::connect(&server, &FakeAgentServer::messageReceived, &app, [&out](QJsonObject msg) {
        if (msg.contains(QStringLiteral("token"))) msg.insert(QStringLiteral("token"), QStringLiteral("***"));
        out << QJsonDocument(msg).toJson(QJsonDocument::Compact) << Qt::endl;
    });
    out << "listening on ws://127.0.0.1:" << server.port() << "/ws/agent" << Qt::endl;
    return app.exec();
}
