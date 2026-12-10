// 一般頁：介面語言（右側按鈕開啟 LanguageDialog 選擇）與關於（顯示版本號，來自 Qt.application.version）。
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

    LanguageDialog {
        id: languageDialog
        roles: page.roles
    }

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

            Button {
                id: languageButton
                Layout.alignment: Qt.AlignVCenter
                text: Language.locale === "en" ? "English" : "繁體中文"
                Accessible.name: qsTr("Language")
                onClicked: languageDialog.open()
                contentItem: Text {
                    text: languageButton.text
                    font.pixelSize: 14
                    color: page.roles.onSecondaryContainer
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    implicitWidth: 170
                    implicitHeight: 34
                    radius: 6
                    color: page.roles.secondaryContainer
                    border.width: languageButton.visualFocus ? 1 : 0
                    border.color: page.roles.primary
                }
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
