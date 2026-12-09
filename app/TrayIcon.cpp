// 系統匣圖示與主視窗的隱藏／顯示。圖示與選單文字在程式內產生，不依賴圖檔。
//
//   建構：設圖示與選單、攔截主視窗的 Close、顯示系統匣圖示
//        |
//        +--> 關閉主視窗（非結束中）：忽略 Close、hide()，程式繼續回報狀態
//        +--> 左鍵、雙擊、選單「開啟」：reveal() 顯示並拉到前景
//        +--> 選單「結束」：m_quitting = true，QCoreApplication::quit()
//        +--> 連線狀態變化：更新提示文字「RiserBot 桌面版 - 狀態」
//        +--> 語言變化：retranslate() 重設選單文字與提示文字
#include "TrayIcon.h"

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QPainter>
#include <QPixmap>
#include <QQuickWindow>
#include <QRectF>
#include <QWindow>

#include "ConnectionViewModel.h"
#include "LocaleManager.h"

namespace {
const char kAccentHex[] = "#2F9BFF";
const int kIconSizes[] = {16, 24, 32, 48, 64, 256};
}  // namespace

TrayIcon::TrayIcon(QQuickWindow *window, QObject *parent) : QObject(parent), m_window(window) {
    m_tray.setIcon(appIcon());
    m_tray.setContextMenu(&m_menu);
    m_openAction = m_menu.addAction(QString());
    m_quitAction = m_menu.addAction(QString());
    connect(m_openAction, &QAction::triggered, this, [this] { reveal(m_window); });
    connect(m_quitAction, &QAction::triggered, this, [this] {
        m_quitting = true;
        QCoreApplication::quit();
    });
    connect(&m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            reveal(m_window);
    });

    m_window->installEventFilter(this);
    connect(ConnectionViewModel::instance(), &ConnectionViewModel::stateChanged, this, &TrayIcon::updateTooltip);
    connect(LocaleManager::instance(), &LocaleManager::localeChanged, this, &TrayIcon::retranslate);
    retranslate();
    m_tray.show();
}

void TrayIcon::reveal(QWindow *window) {
    if (!window)
        return;
    // 最小化時要先清掉旗標，否則 show() 之後視窗仍是最小化的。
    if (window->windowStates() & Qt::WindowMinimized)
        window->setWindowStates(window->windowStates() & ~Qt::WindowMinimized);
    // 用 setVisible 而非 show()：show() 會呼叫 showNormal()，把最大化的視窗還原。
    window->setVisible(true);
    window->raise();
    window->requestActivate();
}

QIcon TrayIcon::appIcon() {
    QIcon icon;
    for (const int size : kIconSizes) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(QLatin1String(kAccentHex)));
        const qreal radius = size * 0.22;
        painter.drawRoundedRect(QRectF(0, 0, size, size), radius, radius);

        QFont font = painter.font();
        font.setBold(true);
        font.setPixelSize(qRound(size * 0.62));
        painter.setFont(font);
        painter.setPen(Qt::white);
        const QString letter = QStringLiteral("R");
        const QRectF ink = QFontMetricsF(font).tightBoundingRect(letter);
        painter.drawText(QPointF((size - ink.width()) / 2 - ink.left(),
                                (size - ink.height()) / 2 - ink.top()), letter);
        painter.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

bool TrayIcon::eventFilter(QObject *watched, QEvent *event) {
    // 結束時不能攔截，否則 quit() 關不掉視窗。
    if (watched == m_window && event->type() == QEvent::Close && !m_quitting) {
        event->ignore();
        m_window->hide();
        return true;
    }
    return QObject::eventFilter(watched, event);
}

void TrayIcon::retranslate() {
    m_openAction->setText(tr("Open"));
    m_quitAction->setText(tr("Quit"));
    updateTooltip();
}

void TrayIcon::updateTooltip() {
    // Windows 的提示文字只有一行，所以用分隔字元接在一起。
    m_tray.setToolTip(tr("RiserBot Desktop") + QStringLiteral(" - ") + stateText());
}

QString TrayIcon::stateText() const {
    const QString state = ConnectionViewModel::instance()->state();
    if (state == QLatin1String("online"))
        return tr("Connected");
    if (state == QLatin1String("connecting"))
        return tr("Connecting…");
    return tr("Disconnected");
}
