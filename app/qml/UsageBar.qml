// 細進度條（CPU、GPU、記憶體、磁碟）：value 為 0..1，軌道用 surfaceContainerHighest、填色用 primary。
import QtQuick
import QtQuick.Controls

ProgressBar {
    id: bar

    // 由上層傳入的配色（Palette.js 的 roles）
    required property var roles

    from: 0
    to: 1
    implicitWidth: 220
    implicitHeight: 4

    background: Rectangle {
        implicitHeight: 4
        radius: 2
        color: bar.roles.surfaceContainerHighest
    }

    contentItem: Item {
        implicitHeight: 4

        Rectangle {
            width: bar.visualPosition * parent.width
            height: parent.height
            radius: 2
            color: bar.roles.primary
        }
    }
}
