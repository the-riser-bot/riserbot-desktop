// 新增／編輯快速啟動項目的對話框：名稱、路徑（可選檔案或直接輸入 URI）、引數（空白分隔）、圖示。
// editId 為空表示新增，否則編輯該 id。存檔失敗時留在對話框並顯示原因。
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import RiserBotDesktop

Dialog {
    id: dlg

    // 由上層傳入的配色（Palette.js 的 roles）與錯誤碼對應的文字函式
    required property var roles
    required property var errorText
    property string editId: ""
    property var originalArgs: []
    readonly property var iconChoices: ["apps", "calc", "note", "gamepad", "chat", "music", "globe", "monitor", "camera",
                                        "home", "key", "play", "mic", "palette", "timer", "calendar", "clock", "server", "chip"]
    // 路徑是 URI 或 .lnk 時引數無效
    readonly property bool takesArgs: pathField.text.indexOf("://") < 0 && !pathField.text.toLowerCase().endsWith(".lnk")

    function openNew() {
        editId = ""
        originalArgs = []
        nameField.text = ""
        pathField.text = ""
        argsField.text = ""
        iconBox.currentIndex = 0
        message.text = ""
        open()
    }
    function openEdit(id, name, icon, path, args) {
        editId = id
        originalArgs = args
        nameField.text = name
        pathField.text = path
        argsField.text = args.join(" ")
        const i = iconChoices.indexOf(icon)
        iconBox.currentIndex = i < 0 ? 0 : i
        message.text = ""
        open()
    }
    // 引數文字沒動就沿用原本的陣列（避免含空白的引數被拆開）
    function currentArgs() {
        if (!takesArgs) return []
        if (argsField.text === originalArgs.join(" ")) return originalArgs
        return argsField.text.split(/\s+/).filter(s => s !== "")
    }
    function save() {
        const ok = editId === ""
            ? Launcher.add(nameField.text.trim(), iconChoices[iconBox.currentIndex], pathField.text.trim(), currentArgs()) !== ""
            : Launcher.update(editId, nameField.text.trim(), iconChoices[iconBox.currentIndex], pathField.text.trim(), currentArgs())
        if (ok) close()
        else message.text = errorText(Launcher.lastError)
    }

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(460, Overlay.overlay ? Overlay.overlay.width - 32 : 460)
    title: editId === "" ? qsTr("Add app") : qsTr("Edit app")
    padding: 20
    background: Rectangle {
        radius: 16
        color: dlg.roles.surfaceContainerHigh
    }

    FileDialog {
        id: picker
        title: qsTr("Choose a program or shortcut")
        nameFilters: [qsTr("Programs and shortcuts (*.exe *.lnk)"), qsTr("All files (*)")]
        onAccepted: {
            pathField.text = decodeURIComponent(selectedFile.toString().replace(/^file:\/\/\/?/, ""))
            if (nameField.text === "") {
                const base = pathField.text.split("/").pop()
                nameField.text = base.replace(/\.[^.]*$/, "")
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: 12

        Text {
            text: qsTr("Name")
            color: dlg.roles.onSurfaceVariant
            font.pixelSize: 13
        }
        FieldBox {
            id: nameField
            Layout.fillWidth: true
            roles: dlg.roles
            maximumLength: 24
            Accessible.name: qsTr("Name")
        }

        Text {
            text: qsTr("Program, shortcut or link")
            color: dlg.roles.onSurfaceVariant
            font.pixelSize: 13
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            FieldBox {
                id: pathField
                Layout.fillWidth: true
                roles: dlg.roles
                placeholderText: qsTr("C:\\path\\app.exe or steam://open/main")
                Accessible.name: qsTr("Program, shortcut or link")
            }
            Button {
                text: qsTr("Browse…")
                flat: true
                onClicked: picker.open()
            }
        }

        Text {
            text: qsTr("Arguments (separated by spaces)")
            color: dlg.roles.onSurfaceVariant
            font.pixelSize: 13
        }
        FieldBox {
            id: argsField
            Layout.fillWidth: true
            roles: dlg.roles
            readOnly: !dlg.takesArgs
            Accessible.name: qsTr("Arguments")
        }

        Text {
            text: qsTr("Icon")
            color: dlg.roles.onSurfaceVariant
            font.pixelSize: 13
        }
        FilledComboBox {
            id: iconBox
            Layout.preferredWidth: 200
            roles: dlg.roles
            model: dlg.iconChoices
            Accessible.name: qsTr("Icon")
        }

        Text {
            id: message
            Layout.fillWidth: true
            visible: text !== ""
            color: "#d32f2f"
            font.pixelSize: 13
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8
            Button {
                text: qsTr("Cancel")
                flat: true
                onClicked: dlg.close()
            }
            Button {
                text: qsTr("Save")
                highlighted: true
                onClicked: dlg.save()
            }
        }
    }
}
