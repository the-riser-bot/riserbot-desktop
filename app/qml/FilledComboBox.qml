// 緊湊的下拉選單：與 FieldBox 相同的填色圓角框，右側一個小三角；彈出清單也用同一組配色（深淺色都清楚）。
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Shapes

ComboBox {
    id: box

    // 由上層傳入的配色（Palette.js 的 roles）
    required property var roles

    implicitWidth: 160
    implicitHeight: 34
    leftPadding: 12
    rightPadding: 30
    topPadding: 0
    bottomPadding: 0

    contentItem: Text {
        text: box.displayText
        font: box.font
        color: box.roles.onSecondaryContainer
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        leftPadding: box.leftPadding
    }

    background: Rectangle {
        radius: 6
        color: box.roles.secondaryContainer
        border.width: box.visualFocus ? 1 : 0
        border.color: box.roles.primary
    }

    indicator: Shape {
        x: box.width - 24
        y: (box.height - height) / 2
        width: 12
        height: 7
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: "transparent"
            fillColor: box.roles.onSecondaryContainer
            startX: 0
            startY: 0
            PathLine { x: 12; y: 0 }
            PathLine { x: 6; y: 7 }
        }
    }

    popup: Popup {
        y: box.height + 4
        width: box.width
        padding: 4

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: box.popup.visible ? box.delegateModel : null
            currentIndex: box.highlightedIndex
        }

        background: Rectangle {
            radius: 6
            color: box.roles.surfaceContainerHigh
            border.width: 1
            border.color: box.roles.outlineVariant
        }
    }

    delegate: ItemDelegate {
        id: item

        required property int index

        width: box.width - 8
        implicitHeight: 34
        leftPadding: 10
        rightPadding: 10
        highlighted: box.highlightedIndex === index

        contentItem: Text {
            text: box.textAt(item.index)
            font: box.font
            color: box.roles.onSurface
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: 4
            color: item.highlighted ? box.roles.secondaryContainer : "transparent"
        }
    }
}
