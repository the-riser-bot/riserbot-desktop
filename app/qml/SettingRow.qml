// 設定列（對應 riserbot-frontend 的 SettingItem）：左側 24 px 圖示（x=16）、標題 16 px、副標 14 px；
// 有副標高 72，否則 56。右側是控制項插槽（放進來的子物件排在右側）。列之間不畫框線。
import QtQuick
import QtQuick.Layouts

Item {
    id: row

    property string icon: ""
    property string title: ""
    property string summary: ""
    property color summaryColor: roles.onSurfaceVariant
    // 由上層傳入的配色（Palette.js 的 roles）
    required property var roles
    default property alias trailing: right.data

    Layout.fillWidth: true
    implicitWidth: 400
    implicitHeight: summary !== "" ? 72 : 56

    Icon {
        id: ic
        visible: row.icon !== ""
        x: 16
        anchors.verticalCenter: parent.verticalCenter
        name: row.icon
        size: 24
        color: row.roles.onSurfaceVariant
    }

    Column {
        anchors.left: row.icon !== "" ? ic.right : parent.left
        anchors.leftMargin: 16
        anchors.right: right.left
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Text {
            width: parent.width
            text: row.title
            color: row.roles.onSurface
            font.pixelSize: 16
            elide: Text.ElideRight
        }
        Text {
            visible: row.summary !== ""
            width: parent.width
            text: row.summary
            color: row.summaryColor
            font.pixelSize: 14
            wrapMode: Text.WordWrap
        }
    }

    RowLayout {
        id: right
        anchors.right: parent.right
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 10
    }
}
