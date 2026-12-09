// 快速啟動頁：管理 Pi「Apps」頁的 App 清單（plan.md F8）。清單由 Launcher（LauncherModel）提供，
// 每次修改立即存檔並送給 Pi。每列：圖示、名稱、路徑，右側上移、下移、測試、編輯、刪除。
// 上方「從範本加入」（只列已安裝、尚未加入的）與「自訂」，達上限時停用。
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RiserBotDesktop

Flickable {
    id: page

    // 由 Main.qml 傳入的配色（Palette.js 的 roles）
    required property var roles
    property var templateList: []
    property string notice: ""
    property bool noticeIsError: false
    readonly property bool full: Launcher.count >= Launcher.maxApps

    function errorText(code) {
        switch (code) {
        case "limit": return qsTr("The list is full (%1 apps at most).").arg(Launcher.maxApps)
        case "invalid": return qsTr("Check the name (1–24 characters), the path or link, and the icon.")
        case "save_failed": return qsTr("Could not save launcher.json.")
        case "not_found": return qsTr("That app no longer exists.")
        case "unknown_id": return qsTr("That app no longer exists.")
        case "spawn_failed": return qsTr("Windows could not start it.")
        default: return code
        }
    }

    contentHeight: col.implicitHeight + 16
    clip: true
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

    Connections {
        target: Launcher
        function onTestResult(id, ok, error) {
            page.noticeIsError = !ok
            page.notice = ok ? qsTr("Started.")
                : (error === "not_found" ? qsTr("That program or link was not found on this PC.") : page.errorText(error))
        }
        function onLastErrorChanged() {
            if (Launcher.lastError !== "") {
                page.noticeIsError = true
                page.notice = page.errorText(Launcher.lastError)
            }
        }
    }

    ColumnLayout {
        id: col
        y: 8
        width: page.width
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            spacing: 8

            Button {
                text: qsTr("Add from template")
                enabled: !page.full
                onClicked: {
                    page.templateList = Launcher.templates()
                    templateDialog.open()
                }
            }
            Button {
                text: qsTr("Custom")
                enabled: !page.full
                onClicked: editDialog.openNew()
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: page.full ? qsTr("List full") : qsTr("%1 / %2").arg(Launcher.count).arg(Launcher.maxApps)
                color: page.roles.onSurfaceVariant
                font.pixelSize: 14
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.topMargin: 8
            visible: page.notice !== ""
            text: page.notice
            color: page.noticeIsError ? "#d32f2f" : page.roles.primary
            font.pixelSize: 14
            wrapMode: Text.WordWrap
        }

        Text {
            Layout.fillWidth: true
            Layout.margins: 16
            visible: Launcher.count === 0
            text: qsTr("No apps yet. Add one from a template or choose your own.")
            color: page.roles.onSurfaceVariant
            font.pixelSize: 14
            wrapMode: Text.WordWrap
        }

        Repeater {
            model: Launcher

            delegate: SettingRow {
                id: row

                required property var model
                required property int index

                roles: page.roles
                icon: row.model.icon
                title: row.model.name
                summary: row.model.path

                IconButton {
                    roles: page.roles
                    iconName: "arrow-up"
                    text: qsTr("Move up")
                    enabled: row.index > 0
                    onClicked: Launcher.move(row.model.appId, -1)
                }
                IconButton {
                    roles: page.roles
                    iconName: "arrow-down"
                    text: qsTr("Move down")
                    enabled: row.index < Launcher.count - 1
                    onClicked: Launcher.move(row.model.appId, 1)
                }
                IconButton {
                    roles: page.roles
                    iconName: "play"
                    text: qsTr("Test")
                    onClicked: Launcher.test(row.model.appId)
                }
                IconButton {
                    roles: page.roles
                    iconName: "gear"
                    text: qsTr("Edit")
                    onClicked: editDialog.openEdit(row.model.appId, row.model.name, row.model.icon, row.model.path, row.model.args)
                }
                IconButton {
                    roles: page.roles
                    iconName: "stop"
                    text: qsTr("Remove")
                    onClicked: Launcher.remove(row.model.appId)
                }
            }
        }
    }

    LauncherEditDialog {
        id: editDialog
        roles: page.roles
        errorText: page.errorText
    }

    Dialog {
        id: templateDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(360, Overlay.overlay ? Overlay.overlay.width - 32 : 360)
        title: qsTr("Add from template")
        padding: 12
        background: Rectangle {
            radius: 16
            color: page.roles.surfaceContainerHigh
        }

        contentItem: ColumnLayout {
            spacing: 4

            Text {
                Layout.fillWidth: true
                visible: page.templateList.length === 0
                text: qsTr("No more installed apps were found. Use Custom to add one.")
                color: page.roles.onSurfaceVariant
                font.pixelSize: 14
                wrapMode: Text.WordWrap
            }
            Repeater {
                model: page.templateList

                delegate: SettingRow {
                    id: tpl

                    required property var modelData

                    roles: page.roles
                    icon: tpl.modelData.icon
                    title: tpl.modelData.name
                    implicitHeight: 56

                    Button {
                        text: qsTr("Add")
                        onClicked: {
                            Launcher.add(tpl.modelData.name, tpl.modelData.icon, tpl.modelData.path, [])
                            templateDialog.close()
                        }
                    }
                }
            }
        }
    }
}
