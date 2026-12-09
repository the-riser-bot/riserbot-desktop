// 單一實例的鎖與通知。鎖檔在系統暫存資料夾，檔名與管道名都含使用者名稱的雜湊，所以不同使用者互不影響。
//
//   becomePrimary()
//        |
//        |-- tryLock(0) 失敗且 LockFailedError ──> 回 false（已有第一個實例）
//        |-- tryLock(0) 失敗、其他錯誤 ──> qWarning，仍當第一個實例往下
//        v
//   removeServer() -> listen(管道名) -> 回 true；之後 acceptClient() 收 "show" -> showRequested()
//
//   notifyPrimary()（第二個實例）
//        |
//        v
//   AllowSetForegroundWindow(ASFW_ANY) -> 連上管道 -> 寫入 "show\n" -> 等寫完 -> 返回（呼叫端結束）
#include "SingleInstance.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QLocalSocket>
#include <QStandardPaths>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
const char kShowCommand[] = "show\n";
const int kConnectTimeoutMs = 2000;
const int kWriteTimeoutMs = 2000;

// 使用者名稱的 SHA-1 前 16 個十六進位字元，當作鎖檔與管道名稱的一部分。
// 不直接用名稱：非 ASCII 名稱去掉字元後會互相撞名。
QString userPart() {
    QString name = qEnvironmentVariable("USERNAME");
    if (name.isEmpty())
        name = qEnvironmentVariable("USER");
    if (name.isEmpty())
        name = QStringLiteral("user");
    const QByteArray digest = QCryptographicHash::hash(name.toUtf8(), QCryptographicHash::Sha1);
    return QString::fromLatin1(digest.toHex().left(16));
}
}  // namespace

SingleInstance::SingleInstance(QObject *parent)
    : QObject(parent),
      m_name(QStringLiteral("riserbot-desktop-") + userPart()),
      m_lock(QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                 .filePath(m_name + QStringLiteral(".lock"))) {
    // 不用逾時判斷陳舊鎖：QLockFile 會檢查持有者的程序是否還在，已死的程序留下的鎖會被自動移除。
    m_lock.setStaleLockTime(0);
    connect(&m_server, &QLocalServer::newConnection, this, &SingleInstance::acceptClient);
}

bool SingleInstance::becomePrimary() {
    if (!m_lock.tryLock(0)) {
        // 只有鎖被其他實例持有才代表已有第一個實例；其他錯誤（例如暫存資料夾不可寫）不能讓程式無法啟動。
        if (m_lock.error() == QLockFile::LockFailedError)
            return false;
        qWarning().noquote() << "single instance: lock file error" << static_cast<int>(m_lock.error())
                             << "(continuing as primary)";
    }
    // 持有鎖時管道一定是自己的，殘留的舊管道可以直接清掉。
    QLocalServer::removeServer(m_name);
    if (!m_server.listen(m_name))
        qWarning().noquote() << "single instance: cannot listen on" << m_name << m_server.errorString();
    return true;
}

void SingleInstance::notifyPrimary() {
#ifdef _WIN32
    // 讓第一個實例可以把視窗拉到前景（Windows 會擋住背景程序搶前景）。
    AllowSetForegroundWindow(ASFW_ANY);
#endif
    QLocalSocket socket;
    socket.connectToServer(m_name);
    if (!socket.waitForConnected(kConnectTimeoutMs)) {
        qWarning().noquote() << "single instance: no running instance to notify";
        return;
    }
    socket.write(kShowCommand);
    socket.flush();
    // 等資料真的寫進管道再離開，否則 show 可能會遺失。
    if (!socket.waitForBytesWritten(kWriteTimeoutMs))
        qWarning().noquote() << "single instance: show command not written";
    socket.disconnectFromServer();
}

void SingleInstance::acceptClient() {
    while (QLocalSocket *client = m_server.nextPendingConnection()) {
        // 資料可能在 readyRead 或 disconnected 才被讀到（對端寫完就關），兩邊都檢查；readAll 讀完後第二次為空，不會重複發出。
        const auto check = [this, client]() {
            if (client->readAll().contains("show"))
                emit showRequested();
        };
        connect(client, &QLocalSocket::readyRead, this, check);
        connect(client, &QLocalSocket::disconnected, this, [check, client]() {
            check();
            client->deleteLater();
        });
    }
}
