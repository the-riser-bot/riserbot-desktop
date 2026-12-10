// 緊湊的輸入框：填色圓角框取代 Material 的底線樣式，焦點時外框變 primary；唯讀時淡化。
// 提示文字用 hint，不要用 placeholderText：Material 樣式會在有內容時把它浮到上緣，壓在這個矮框的邊上。
import QtQuick
import QtQuick.Controls

TextField {
    id: field

    // 由上層傳入的配色（Palette.js 的 roles）
    required property var roles
    // 欄位空白時顯示的提示
    property string hint: ""

    implicitWidth: 200
    implicitHeight: 34
    leftPadding: 10
    rightPadding: 10
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter
    selectByMouse: true
    color: roles.onSecondaryContainer
    selectionColor: roles.primary
    selectedTextColor: roles.onPrimary

    Text {
        anchors.fill: parent
        anchors.leftMargin: field.leftPadding
        anchors.rightMargin: field.rightPadding
        visible: field.length === 0 && field.preeditText === ""
        text: field.hint
        font: field.font
        color: field.roles.onSurfaceVariant
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: 6
        color: field.roles.secondaryContainer
        border.width: field.activeFocus ? 1 : 0
        border.color: field.roles.primary
        opacity: field.readOnly ? 0.7 : 1
    }
}
