// 本機狀態的 ViewModel：attach() 後立刻取一次樣本，之後每秒一次；每次取樣更新 QML 屬性並發出 sampled()。
// 容量文字的規則與 riserbot-frontend 的 PcViewModel::capacityText 相同（總量超過 128 GB 改用 TB、兩位小數）。
//
//   attach(info): 存下採樣器 -> 讀一次電腦資訊 -> 啟動 1 秒計時器 -> tick()
//        |
//        v
//   tick(): info->sample() -> m_sample
//        |
//        +--> emit sampleChanged()   （QML 重新讀屬性）
//        +--> emit sampled(sample)   （main 接到 AgentClient::sendStatus）
#include "StatusViewModel.h"

namespace {
const int kTickMs = 1000;
const double kTbThresholdGb = 128.0;

// 已用 / 總量，總量超過 128 GB 時以 TB 顯示（兩位小數），否則以 GB 顯示（一位小數）。
QString capacityText(double usedGb, double totalGb) {
    const bool tb = totalGb > kTbThresholdGb;
    const double div = tb ? 1024.0 : 1.0;
    const int prec = tb ? 2 : 1;
    return QStringLiteral("%1 / %2 %3")
        .arg(usedGb / div, 0, 'f', prec)
        .arg(totalGb / div, 0, 'f', prec)
        .arg(tb ? QStringLiteral("TB") : QStringLiteral("GB"));
}

double percentOf(double used, double total) {
    return total > 0 ? used / total * 100.0 : 0.0;
}
}  // namespace

StatusViewModel::StatusViewModel(QObject *parent) : QObject(parent) {
    m_timer.setInterval(kTickMs);
    connect(&m_timer, &QTimer::timeout, this, &StatusViewModel::tick);
}

void StatusViewModel::attach(ISystemInfo *info) {
    m_info = info;
    m_pcInfo = info->info();
    emit infoChanged();
    m_timer.start();
    tick();
}

QString StatusViewModel::ramSize() const {
    // 系統回報的總量會扣掉硬體保留的部分（32 GB 回報 31.9），四捨五入成整數
    return m_sample.ramTotalGB > 0 ? QStringLiteral("%1 GB").arg(qRound(m_sample.ramTotalGB)) : QString();
}

double StatusViewModel::ram() const {
    return percentOf(m_sample.ramUsedGB, m_sample.ramTotalGB);
}

QString StatusViewModel::ramText() const {
    return capacityText(m_sample.ramUsedGB, m_sample.ramTotalGB);
}

double StatusViewModel::disk() const {
    return percentOf(m_sample.diskUsedGB, m_sample.diskTotalGB);
}

QString StatusViewModel::diskText() const {
    return capacityText(m_sample.diskUsedGB, m_sample.diskTotalGB);
}

void StatusViewModel::tick() {
    if (!m_info)
        return;
    m_sample = m_info->sample();
    emit sampleChanged();
    emit sampled(m_sample);
}
