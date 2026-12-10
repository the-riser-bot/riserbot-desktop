// 視窗底部的單行狀態列：連線狀態、後端位址、連線時間、收發次數、最後收到訊息的時間、最近的錯誤。
// 狀態與錯誤的文字由上層傳入（與連線頁共用同一份）。
import QtQuick
import QtQuick.Layouts
import RiserBotDesktop

Rectangle {
    id: panel

    required property var roles
    required property string stateText
    // 空字串 = 沒有錯誤
    required property string errorText

    implicitHeight: 32
    radius: 12
    color: roles.surfaceContainerLow

    component Info: Text {
        color: panel.roles.onSurfaceVariant
        font.pixelSize: 12
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 14

        RowLayout {
            spacing: 6
            Rectangle {
                implicitWidth: 8
                implicitHeight: 8
                radius: 4
                color: Connection.state === "online" ? "#4caf50"
                       : (Connection.state === "connecting" ? "#ffb300" : panel.roles.onSurfaceVariant)
            }
            Info {
                text: panel.stateText
                color: panel.roles.onSurface
            }
        }
        // 視窗窄的時候先縮短位址與錯誤文字
        Info {
            Layout.fillWidth: true
            text: "ws://%1:%2/ws/agent".arg(Connection.host).arg(Connection.port)
            elide: Text.ElideRight
        }
        Info {
            visible: Traffic.uptime !== ""
            text: qsTr("Uptime %1").arg(Traffic.uptime)
        }
        Info { text: qsTr("Sent %1").arg(Traffic.sentCount) }
        Info { text: qsTr("Received %1").arg(Traffic.receivedCount) }
        Info {
            text: qsTr("Last received %1").arg(Traffic.lastReceived !== "" ? Traffic.lastReceived : "—")
        }
        Info {
            Layout.maximumWidth: panel.width * 0.3
            text: panel.errorText !== "" ? qsTr("Error: %1").arg(panel.errorText) : qsTr("No errors")
            color: panel.errorText !== "" ? panel.roles.error : panel.roles.onSurfaceVariant
            elide: Text.ElideRight
        }
    }
}
