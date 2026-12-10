// 這台電腦頁：最上面是電腦資訊卡（名稱、CPU、GPU、RAM、系統），下面是 CPU、GPU、記憶體、磁碟（副標為數值，右側細進度條）與下載、上傳速率（MB/s）。
// 數值每秒由 StatusViewModel 更新。
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RiserBotDesktop

Flickable {
    id: page

    // 由 Main.qml 傳入的配色（Palette.js 的 roles）
    required property var roles

    contentHeight: col.implicitHeight + 16
    clip: true
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

    ColumnLayout {
        id: col
        y: 8
        width: page.width
        spacing: 0

        PcInfoCard {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.bottomMargin: 8
            roles: page.roles
        }

        SettingRow {
            roles: page.roles
            icon: "chip"
            implicitHeight: 64
            title: qsTr("CPU")
            summary: Math.round(Status.cpu) + "%"
            UsageBar {
                Layout.alignment: Qt.AlignVCenter
                roles: page.roles
                Layout.preferredWidth: 220
                value: Status.cpu / 100
            }
        }

        SettingRow {
            roles: page.roles
            icon: "chip"
            implicitHeight: 64
            title: qsTr("GPU")
            summary: Math.round(Status.gpu) + "%"
            UsageBar {
                Layout.alignment: Qt.AlignVCenter
                roles: page.roles
                Layout.preferredWidth: 220
                value: Status.gpu / 100
            }
        }

        SettingRow {
            roles: page.roles
            icon: "server"
            implicitHeight: 64
            title: qsTr("Memory")
            summary: Status.ramText
            UsageBar {
                Layout.alignment: Qt.AlignVCenter
                roles: page.roles
                Layout.preferredWidth: 220
                value: Status.ram / 100
            }
        }

        SettingRow {
            roles: page.roles
            icon: "module"
            implicitHeight: 64
            title: qsTr("Disk")
            summary: Status.diskText
            UsageBar {
                Layout.alignment: Qt.AlignVCenter
                roles: page.roles
                Layout.preferredWidth: 220
                value: Status.disk / 100
            }
        }

        SettingRow {
            roles: page.roles
            icon: "arrow-down"
            implicitHeight: 64
            title: qsTr("Download")
            summary: qsTr("%1 MB/s").arg(Status.down.toFixed(1))
        }

        SettingRow {
            roles: page.roles
            icon: "arrow-up"
            implicitHeight: 64
            title: qsTr("Upload")
            summary: qsTr("%1 MB/s").arg(Status.up.toFixed(1))
        }
    }
}
