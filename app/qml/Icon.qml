// 圖示：Material Symbols Rounded 字型的字形，依 app 內部名稱查 IconGlyphs.js（external/ui-common，與 riserbot-frontend 共用的圖示表）。
import QtQuick
import "IconGlyphs.js" as G

Item {
    id: root

    property string name: ""
    property int size: 24
    required property color color

    implicitWidth: size
    implicitHeight: size

    readonly property string glyph: {
        const g = G.glyphs[name]
        if (g === undefined && name !== "")
            console.warn("Icon: unknown name '" + name + "'")
        return g === undefined ? "" : g
    }

    Text {
        anchors.fill: parent
        text: root.glyph
        color: root.color
        font.family: "Material Symbols Rounded"
        font.pixelSize: root.size
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
