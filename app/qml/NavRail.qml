// 左側導覽卡：五個圖示按鈕（連線、這台電腦、一般、快速啟動、除錯），選中者底色 secondaryContainer；按下時發出 selected(index)。
// 每個按鈕是 AbstractButton：可用 Tab 聚焦，Space／Return／Enter 觸發，焦點時外框 2 px primary。
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Rectangle {
    id: rail

    required property var roles
    property int current: 0
    readonly property var items: [
        { icon: "wifi", label: qsTr("Connection") },
        { icon: "monitor", label: qsTr("This PC") },
        { icon: "sliders", label: qsTr("General") },
        { icon: "apps", label: qsTr("Quick launch") },
        { icon: "menu", label: qsTr("Debug") }
    ]
    signal selected(int index)

    radius: 12
    color: roles.surfaceContainerLow

    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 9
        spacing: 6

        Repeater {
            model: rail.items

            delegate: AbstractButton {
                id: btn

                required property var modelData
                required property int index
                readonly property bool isCurrent: rail.current === btn.index

                width: 52
                height: 46
                padding: 0
                focusPolicy: Qt.StrongFocus
                hoverEnabled: true
                Accessible.role: Accessible.Button
                Accessible.name: btn.modelData.label

                // 背景：選中底色、狀態層（按下 0.10、hover 0.08）與焦點外框（2 px primary）
                background: Rectangle {
                    radius: 14
                    color: btn.isCurrent ? rail.roles.secondaryContainer : "transparent"
                    border.width: btn.visualFocus ? 2 : 0
                    border.color: rail.roles.primary

                    Rectangle {
                        anchors.fill: parent
                        radius: 14
                        color: rail.roles.onSurfaceVariant
                        opacity: btn.down ? 0.10 : (btn.hovered ? 0.08 : 0)
                    }
                }

                contentItem: Item {
                    Icon {
                        anchors.centerIn: parent
                        name: btn.modelData.icon
                        size: 24
                        color: btn.isCurrent ? rail.roles.onSecondaryContainer : rail.roles.onSurfaceVariant
                    }
                }

                // Space 由 AbstractButton 處理；Return／Enter 在此補上
                Keys.onReturnPressed: btn.clicked()
                Keys.onEnterPressed: btn.clicked()

                onClicked: rail.selected(btn.index)
            }
        }
    }
}
