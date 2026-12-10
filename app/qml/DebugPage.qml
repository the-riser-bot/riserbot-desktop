// 除錯頁：列出與後端收發的訊息（↑ 送出、↓ 收到），可暫停、清除、隱藏頻繁的 status。
// 停在最底部時自動跟著新訊息捲動；往上捲看舊訊息時不跳動。
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RiserBotDesktop

Item {
    id: page

    // 由 Main.qml 傳入的配色（Palette.js 的 roles）
    required property var roles

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            spacing: 8

            CheckBox {
                text: qsTr("Hide status")
                checked: Traffic.hideStatus
                onToggled: Traffic.hideStatus = checked
            }
            Item { Layout.fillWidth: true }
            Button {
                text: Traffic.paused ? qsTr("Resume") : qsTr("Pause")
                flat: true
                onClicked: Traffic.paused = !Traffic.paused
            }
            Button {
                text: qsTr("Clear")
                flat: true
                onClicked: Traffic.clear()
            }
        }

        ListView {
            id: list

            property bool follow: true

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: Traffic
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {
                onPressedChanged: if (!pressed) list.follow = list.atYEnd
            }
            onMovementEnded: follow = atYEnd
            onCountChanged: if (follow) Qt.callLater(positionViewAtEnd)
            onVisibleChanged: if (visible && follow) Qt.callLater(positionViewAtEnd)

            delegate: Column {
                id: entry

                required property string time
                required property bool sent
                required property string type
                required property string body

                width: list.width - 12

                Text {
                    text: "%1  %2  %3".arg(entry.time).arg(entry.sent ? "↑" : "↓").arg(entry.type)
                    color: entry.sent ? page.roles.primary : page.roles.onSurface
                    font.pixelSize: 12
                    font.bold: true
                }
                // TextEdit：內容可以用滑鼠選取複製
                TextEdit {
                    width: parent.width
                    text: entry.body
                    textFormat: TextEdit.PlainText
                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.WrapAnywhere
                    color: page.roles.onSurfaceVariant
                    selectionColor: page.roles.secondaryContainer
                    selectedTextColor: page.roles.onSecondaryContainer
                    font.family: "Consolas"
                    font.pixelSize: 12
                }
            }

            Text {
                anchors.centerIn: parent
                visible: list.count === 0
                text: qsTr("No messages yet.")
                color: page.roles.onSurfaceVariant
                font.pixelSize: 14
            }
        }
    }
}
