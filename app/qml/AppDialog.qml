// 本程式共用的對話框外觀：置中、圓角底，標題在固定高度的標題列中垂直置中。
import QtQuick
import QtQuick.Controls

Dialog {
    id: dlg

    // 由上層傳入的配色（Palette.js 的 roles）
    required property var roles

    modal: true
    anchors.centerIn: Overlay.overlay
    padding: 24
    topPadding: 0

    header: Item {
        implicitHeight: 68

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 24
            anchors.right: parent.right
            anchors.rightMargin: 24
            anchors.verticalCenter: parent.verticalCenter
            text: dlg.title
            color: dlg.roles.onSurface
            font.pixelSize: 22
            elide: Text.ElideRight
        }
    }

    background: Rectangle {
        radius: 16
        color: dlg.roles.surfaceContainerHigh
    }
}
