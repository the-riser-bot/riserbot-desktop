// 主視窗（框架）：上方標題列（齒輪、「RiserBot - 分類」、連線狀態圖示），左側導覽卡，右側內容卡放五個分頁，
// 底部是狀態列。
// 配色取自 external/ui-common 的 Palette.js（藍色，跟隨系統深淺）。
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import RiserBotDesktop
import "Palette.js" as Palette

ApplicationWindow {
    id: win

    readonly property bool dark: Qt.styleHints.colorScheme === Qt.ColorScheme.Dark
    readonly property var roles: Palette.palettes.blue[dark ? "dark" : "light"]
    // 起始分頁（--page，供截圖用）與目前分頁
    property int startPage: 0
    property int page: startPage
    readonly property var pageTitles: [qsTr("Connection"), qsTr("This PC"), qsTr("General"), qsTr("Quick launch"), qsTr("Debug")]

    width: 1024
    height: 700
    minimumWidth: 640
    minimumHeight: 420
    visible: true
    title: qsTr("RiserBot Desktop")
    color: roles.surface

    Material.theme: dark ? Material.Dark : Material.Light
    Material.accent: roles.primary
    Material.primary: roles.primary
    Material.background: roles.surface
    Material.foreground: roles.onSurface

    Item {
        id: header
        height: 52
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top

        Icon {
            id: gear
            x: 16
            anchors.verticalCenter: parent.verticalCenter
            name: "gear"
            size: 24
            color: win.roles.primary
        }
        Text {
            anchors.left: gear.right
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("RiserBot - %1").arg(win.pageTitles[win.page])
            color: win.roles.onSurface
            font.pixelSize: 22
        }
        Icon {
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            name: Connection.state === "online" ? "wifi" : "wifi-0"
            size: 24
            color: Connection.state === "online" ? win.roles.primary : win.roles.onSurfaceVariant
        }
    }

    NavRail {
        id: rail
        anchors.left: parent.left
        anchors.leftMargin: 12
        anchors.top: header.bottom
        anchors.topMargin: 12
        anchors.bottom: statusPanel.top
        anchors.bottomMargin: 12
        width: 64
        roles: win.roles
        current: win.page
        onSelected: index => win.page = index
    }

    Rectangle {
        anchors.left: rail.right
        anchors.leftMargin: 12
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.top: header.bottom
        anchors.topMargin: 12
        anchors.bottom: statusPanel.top
        anchors.bottomMargin: 12
        radius: 12
        color: win.roles.surfaceContainer
        clip: true

        StackLayout {
            anchors.fill: parent
            currentIndex: win.page

            ConnectionPage {
                id: connectionPage
                roles: win.roles
            }
            PcPage { roles: win.roles }
            GeneralPage { roles: win.roles }
            LauncherPage { roles: win.roles }
            DebugPage { roles: win.roles }
        }
    }

    StatusPanel {
        id: statusPanel
        anchors.left: parent.left
        anchors.leftMargin: 12
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12
        roles: win.roles
        stateText: connectionPage.stateText(Connection.state)
        errorText: Connection.error !== "" ? connectionPage.errorText(Connection.error) : ""
    }
}
