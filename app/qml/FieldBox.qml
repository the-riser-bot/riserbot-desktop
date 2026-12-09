// 緊湊的輸入框：填色圓角框取代 Material 的底線樣式，焦點時外框變 primary；唯讀時淡化。
import QtQuick
import QtQuick.Controls

TextField {
    id: field

    // 由上層傳入的配色（Palette.js 的 roles）
    required property var roles

    implicitWidth: 200
    implicitHeight: 34
    leftPadding: 10
    rightPadding: 10
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter
    selectByMouse: true
    color: roles.onSecondaryContainer
    placeholderTextColor: roles.onSurfaceVariant
    selectionColor: roles.primary
    selectedTextColor: roles.onPrimary

    background: Rectangle {
        radius: 6
        color: field.roles.secondaryContainer
        border.width: field.activeFocus ? 1 : 0
        border.color: field.roles.primary
        opacity: field.readOnly ? 0.7 : 1
    }
}
