// 電腦資訊卡：名稱、CPU、GPU、RAM、系統，左欄標籤、右欄內容。內容讀不到時顯示 "—"。
// 型號等字串來自這台電腦本身，不翻譯。
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import RiserBotDesktop

Rectangle {
    id: card

    // 由上層傳入的配色（Palette.js 的 roles）
    required property var roles

    implicitHeight: col.implicitHeight + 24
    radius: 12
    color: card.roles.surfaceContainerHigh

    ColumnLayout {
        id: col
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: 6

        Text {
            Layout.bottomMargin: 4
            text: qsTr("PC info")
            color: card.roles.onSurface
            font.pixelSize: 16
        }

        Repeater {
            model: [
                { label: qsTr("Name"), value: Status.pcName },
                { label: "CPU", value: Status.cpuName },
                { label: "GPU", value: Status.gpuName },
                { label: "RAM", value: Status.ramSize },
                { label: qsTr("System"), value: Status.osName }
            ]

            delegate: RowLayout {
                id: line

                required property var modelData

                Layout.fillWidth: true
                spacing: 12

                Text {
                    Layout.preferredWidth: 48
                    text: line.modelData.label
                    color: card.roles.onSurfaceVariant
                    font.pixelSize: 13
                }
                Text {
                    Layout.fillWidth: true
                    text: line.modelData.value || "—"
                    color: card.roles.onSurface
                    font.pixelSize: 14
                    elide: Text.ElideRight
                }
            }
        }
    }
}
