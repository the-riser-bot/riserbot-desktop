// 通訊紀錄的 ViewModel：把 AgentClient 的收發訊息整理成清單，並統計次數與連線時間。
//
//   AgentClient::traffic(sent, text)
//        |
//        v
//   次數 +1 ──暫停中──> 結束
//        |
//        v
//   取出 type -> 放進 m_all（超過 200 則丟最舊的）
//        |
//        |-- 是 status 且「隱藏 status」──> 不顯示
//        v
//   放進 m_shown，清單多一列
//
//   AgentClient::stateChanged: Online -> 開始計時、每秒更新；離線 -> 停止
#include "TrafficLog.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>

#include "AgentClient.h"

namespace {
const int kMaxEntries = 200;
enum Role { TimeRole = Qt::UserRole + 1, SentRole, TypeRole, BodyRole };
}  // namespace

TrafficLog::TrafficLog(QObject *parent) : QAbstractListModel(parent) {
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &TrafficLog::uptimeChanged);
}

void TrafficLog::attach(AgentClient *client) {
    connect(client, &AgentClient::traffic, this, &TrafficLog::add);
    connect(client, &AgentClient::stateChanged, this, [this, client]() {
        if (client->state() == AgentClient::State::Online) {
            m_online.start();
            m_tick.start();
        } else {
            m_online.invalidate();
            m_tick.stop();
        }
        emit uptimeChanged();
    });
}

int TrafficLog::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_shown.size();
}

QVariant TrafficLog::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_shown.size()) return {};
    const Entry &e = m_shown.at(index.row());
    switch (role) {
    case TimeRole: return e.time;
    case SentRole: return e.sent;
    case TypeRole: return e.type;
    case BodyRole: return e.body;
    }
    return {};
}

QHash<int, QByteArray> TrafficLog::roleNames() const {
    return {{TimeRole, "time"}, {SentRole, "sent"}, {TypeRole, "type"}, {BodyRole, "body"}};
}

void TrafficLog::setPaused(bool paused) {
    if (paused == m_paused) return;
    m_paused = paused;
    emit pausedChanged();
}

void TrafficLog::setHideStatus(bool hide) {
    if (hide == m_hideStatus) return;
    m_hideStatus = hide;
    rebuild();
    emit hideStatusChanged();
}

QString TrafficLog::uptime() const {
    if (!m_online.isValid()) return {};
    const qint64 s = m_online.elapsed() / 1000;
    return QStringLiteral("%1:%2:%3")
        .arg(s / 3600, 2, 10, QLatin1Char('0'))
        .arg(s / 60 % 60, 2, 10, QLatin1Char('0'))
        .arg(s % 60, 2, 10, QLatin1Char('0'));
}

void TrafficLog::clear() {
    m_all.clear();
    rebuild();
}

void TrafficLog::add(bool sent, const QString &text) {
    const QDateTime now = QDateTime::currentDateTime();
    if (sent) {
        ++m_sent;
    } else {
        ++m_received;
        m_lastReceived = now.toString(QStringLiteral("HH:mm:ss"));
    }
    emit countsChanged();
    if (m_paused) return;

    const QString type = QJsonDocument::fromJson(text.toUtf8()).object().value(QStringLiteral("type")).toString();
    const Entry entry{now.toString(QStringLiteral("HH:mm:ss.zzz")), sent, type, text};

    // 清單滿了：丟掉最舊的一則；它若有顯示，一定是顯示清單的第一列。
    if (m_all.size() >= kMaxEntries) {
        const Entry oldest = m_all.takeFirst();
        if (visible(oldest)) {
            beginRemoveRows({}, 0, 0);
            m_shown.removeFirst();
            endRemoveRows();
        }
    }
    m_all.append(entry);
    if (!visible(entry)) return;
    beginInsertRows({}, m_shown.size(), m_shown.size());
    m_shown.append(entry);
    endInsertRows();
}

bool TrafficLog::visible(const Entry &e) const {
    return !(m_hideStatus && e.type == QLatin1String("status"));
}

void TrafficLog::rebuild() {
    beginResetModel();
    m_shown.clear();
    for (const Entry &e : std::as_const(m_all)) {
        if (visible(e)) m_shown.append(e);
    }
    endResetModel();
}
