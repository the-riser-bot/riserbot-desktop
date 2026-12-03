// 系統匣圖示：關閉主視窗時改為隱藏（程式繼續回報狀態），右鍵選單有「開啟」與「結束」，提示文字顯示連線狀態。
// 同時提供 appIcon()（以 QPainter 產生，視窗與系統匣共用）與 reveal()（顯示並拉到前景，給系統匣與第二個實例用）。
#ifndef RISERBOT_APP_TRAYICON_H_
#define RISERBOT_APP_TRAYICON_H_

#include <QIcon>
#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>

class QAction;
class QEvent;
class QQuickWindow;
class QWindow;

class TrayIcon : public QObject {
    Q_OBJECT

public:
    // window 必須是已載入的主視窗。圖示以 parent 為擁有者，隨 parent 銷毀。
    TrayIcon(QQuickWindow *window, QObject *parent = nullptr);

    // 取消最小化、顯示、拉到前景並要求焦點。window 為 nullptr 時什麼都不做。
    static void reveal(QWindow *window);
    // 藍色圓角方塊加白色 R，含多種尺寸；不需要圖檔。
    static QIcon appIcon();

protected:
    // 攔截主視窗的 Close：除非正在結束，否則忽略關閉並隱藏視窗。
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void retranslate();
    void updateTooltip();
    QString stateText() const;

    QQuickWindow *m_window;
    QSystemTrayIcon m_tray;
    QMenu m_menu;
    QAction *m_openAction = nullptr;
    QAction *m_quitAction = nullptr;
    bool m_quitting = false;
};

#endif  // RISERBOT_APP_TRAYICON_H_
