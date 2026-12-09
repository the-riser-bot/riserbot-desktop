// 圖示按鈕（清單列右側的上移、下移、測試、編輯、刪除）：36 px 圓形，hover／按下有狀態層，停用時淡化。
// text 同時是無障礙名稱與 hover 提示。可用 Tab 聚焦，Space／Return／Enter 觸發。
import QtQuick
import QtQuick.Controls

AbstractButton {
    id: btn

    // 由上層傳入的配色（Palette.js 的 roles）
    required property var roles
    property string iconName: ""

    implicitWidth: 36
    implicitHeight: 36
    padding: 0
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    opacity: enabled ? 1 : 0.38
    Accessible.role: Accessible.Button
    Accessible.name: btn.text

    background: Rectangle {
        radius: width / 2
        color: "transparent"
        border.width: btn.visualFocus ? 2 : 0
        border.color: btn.roles.primary

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: btn.roles.onSurfaceVariant
            opacity: btn.down ? 0.10 : (btn.hovered ? 0.08 : 0)
        }
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: btn.iconName
            size: 20
            color: btn.roles.onSurfaceVariant
        }
    }

    ToolTip.visible: hovered && text !== ""
    ToolTip.delay: 600
    ToolTip.text: text

    Keys.onReturnPressed: btn.clicked()
    Keys.onEnterPressed: btn.clicked()
}
