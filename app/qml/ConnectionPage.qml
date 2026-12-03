// 連線頁：狀態列（連線／中斷按鈕）、Pi 主機、埠、Token。連線中（含重試中）欄位改為唯讀；
// 驗證規則與 ConnectionViewModel::isValidToken 相同；副標顯示最近的錯誤或 Connect 停用的原因。
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RiserBotDesktop

Flickable {
    id: page

    // 由 Main.qml 傳入的配色（Palette.js 的 roles）
    required property var roles

    readonly property bool idle: Connection.state === "idle"
    readonly property bool hostValid: hostField.text.trim().length > 0
    readonly property int portNumber: parseInt(portField.text) || 0
    readonly property bool portValid: portField.acceptableInput && portNumber >= 1 && portNumber <= 65535
    // 與 ConnectionViewModel::isValidToken 相同：8..63 個 0x21-0x7E
    readonly property bool tokenValid: /^[\x21-\x7E]{8,63}$/.test(tokenField.text)
    readonly property bool inputValid: hostValid && portValid && tokenValid

    // Connect 停用時，說明第一個不合格的欄位；連線中或欄位都合格時為空字串
    readonly property string hint: {
        if (!idle || inputValid) return "";
        if (!hostValid) return qsTr("Enter the Pi host.");
        if (!portValid) return qsTr("Port must be between 1 and 65535.");
        return qsTr("Token must be 8-63 printable ASCII characters, no spaces.");
    }

    // 把協定錯誤代碼轉成可翻譯的說明；未知代碼原樣顯示
    function errorText(code) {
        switch (code) {
        case "auth_failed": return qsTr("Token rejected by the Pi");
        case "proto_mismatch": return qsTr("Protocol version mismatch");
        case "unreachable": return qsTr("Cannot reach the Pi, retrying");
        case "timeout": return qsTr("Connection timed out, retrying");
        case "closed": return qsTr("Connection lost, retrying");
        case "bad_args": return qsTr("The Pi rejected the request");
        case "too_large": return qsTr("Message too large");
        default: return code;
        }
    }

    function stateText(state) {
        switch (state) {
        case "online": return qsTr("Connected");
        case "connecting": return qsTr("Connecting…");
        default: return qsTr("Disconnected");
        }
    }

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
            icon: Connection.state === "online" ? "wifi" : "wifi-0"
            // 固定高 72：副標出現或消失時，下方欄位不跳動
            implicitHeight: 72
            title: page.stateText(Connection.state)
            // 目前正在輸入的提示優先於舊的錯誤訊息
            summary: page.hint !== "" ? page.hint : (Connection.error !== "" ? page.errorText(Connection.error) : "")
            summaryColor: page.roles.error

            Button {
                id: connectButton
                Layout.alignment: Qt.AlignVCenter
                flat: true
                text: page.idle ? qsTr("Connect") : qsTr("Disconnect")
                enabled: !page.idle || page.inputValid
                onClicked: page.idle
                           ? Connection.connectTo(hostField.text.trim(), page.portNumber, tokenField.text)
                           : Connection.disconnectFromPi()
                contentItem: Text {
                    text: connectButton.text
                    font.pixelSize: 14
                    font.bold: true
                    color: page.roles.primary
                    opacity: connectButton.enabled ? 1 : 0.38
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    implicitWidth: 80
                    implicitHeight: 34
                    radius: 17
                    color: page.roles.primary
                    // 狀態層：按下或鍵盤焦點 0.12、hover 0.08、其餘 0
                    opacity: (connectButton.down || connectButton.visualFocus) ? 0.12
                             : (connectButton.hovered ? 0.08 : 0)
                }
            }
        }

        SettingRow {
            roles: page.roles
            icon: "server"
            title: qsTr("Pi host")
            summary: qsTr("Host name or IP address of the Pi.")

            FieldBox {
                id: hostField
                Layout.alignment: Qt.AlignVCenter
                roles: page.roles
                implicitWidth: 200
                text: Connection.host
                readOnly: !page.idle
                Accessible.name: qsTr("Pi host")
            }
        }

        SettingRow {
            roles: page.roles
            icon: "lan"
            title: qsTr("Port")
            summary: qsTr("WebSocket port of riserbotd.")

            FieldBox {
                id: portField
                Layout.alignment: Qt.AlignVCenter
                roles: page.roles
                implicitWidth: 120
                text: Connection.port
                readOnly: !page.idle
                inputMethodHints: Qt.ImhDigitsOnly
                validator: RegularExpressionValidator { regularExpression: /[0-9]{1,5}/ }
                Accessible.name: qsTr("Port")
            }
        }

        SettingRow {
            roles: page.roles
            icon: "key"
            title: qsTr("Token")
            summary: qsTr("8-63 characters, same as agent.token on the Pi.")

            FieldBox {
                id: tokenField
                Layout.alignment: Qt.AlignVCenter
                roles: page.roles
                implicitWidth: 200
                text: Connection.token
                readOnly: !page.idle
                echoMode: TextInput.Password
                passwordCharacter: "•"
                validator: RegularExpressionValidator { regularExpression: /[\x21-\x7E]{0,63}/ }
                Accessible.name: qsTr("Token")
                // 開頭的圓點不被捲走：載入時與失去焦點時把游標放回最前面
                Component.onCompleted: cursorPosition = 0
                onActiveFocusChanged: if (!activeFocus) cursorPosition = 0
            }
        }
    }
}
