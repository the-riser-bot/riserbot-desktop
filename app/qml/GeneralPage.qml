// 一般頁：介面語言（右側下拉選單，繁體中文／English）與關於（顯示版本號，來自 Qt.application.version）。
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

        SettingRow {
            roles: page.roles
            icon: "globe"
            title: qsTr("Language")
            summary: qsTr("Language of this app.")

            FilledComboBox {
                Layout.alignment: Qt.AlignVCenter
                roles: page.roles
                implicitWidth: 170
                Accessible.name: qsTr("Language")
                model: ["繁體中文", "English"]
                currentIndex: Language.locale === "en" ? 1 : 0
                onActivated: index => Language.locale = index === 1 ? "en" : "zh_TW"
            }
        }

        SettingRow {
            roles: page.roles
            icon: "info"
            title: qsTr("About")
            summary: qsTr("RiserBot Desktop %1").arg(Qt.application.version)
        }
    }
}
