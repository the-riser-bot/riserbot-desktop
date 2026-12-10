// 選擇介面語言的對話框：兩個選項，目前語言打勾；點任一項就套用並關閉。
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RiserBotDesktop

AppDialog {
    id: dlg

    // 語言名稱用各自的語言寫，不翻譯
    readonly property var choices: [{ locale: "zh_TW", name: "繁體中文" }, { locale: "en", name: "English" }]

    width: Math.min(360, Overlay.overlay ? Overlay.overlay.width - 32 : 360)
    title: qsTr("Language")

    contentItem: ColumnLayout {
        spacing: 4

        Repeater {
            model: dlg.choices

            delegate: ItemDelegate {
                id: item

                required property var modelData
                readonly property bool isCurrent: Language.locale === modelData.locale

                Layout.fillWidth: true
                implicitHeight: 48
                leftPadding: 16
                rightPadding: 16
                Accessible.name: modelData.name

                contentItem: RowLayout {
                    Text {
                        Layout.fillWidth: true
                        text: item.modelData.name
                        color: dlg.roles.onSurface
                        font.pixelSize: 16
                    }
                    Icon {
                        visible: item.isCurrent
                        name: "check"
                        size: 22
                        color: dlg.roles.primary
                    }
                }
                background: Rectangle {
                    radius: 10
                    color: item.isCurrent || item.hovered || item.visualFocus
                           ? dlg.roles.secondaryContainer : "transparent"
                }

                onClicked: {
                    Language.locale = modelData.locale
                    dlg.close()
                }
            }
        }
    }
}
