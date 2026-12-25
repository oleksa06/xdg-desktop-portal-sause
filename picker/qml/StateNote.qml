import QtQuick
import Sause.Look

// Says in place why there is nothing to choose.
Column {
    id: root
    property alias icon: glyph.name
    property alias title: heading.text
    property alias detail: detail.text
    property bool spinning
    width: Math.min(parent.width - 2 * Theme.gapL, Theme.noteWidth)
    spacing: Theme.gapS

    Icon {
        id: glyph
        anchors.horizontalCenter: parent.horizontalCenter
        size: Theme.glyphLarge
        color: Theme.muted
        RotationAnimation on rotation {
            running: root.spinning && root.visible
            from: 0; to: 360
            duration: Theme.spin
            loops: Animation.Infinite
        }
    }
    Text {
        id: heading
        width: parent.width
        visible: text
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Theme.text
        font { family: Theme.font; pixelSize: Theme.fontTitle; weight: Font.Medium }
    }
    Text {
        id: detail
        width: parent.width
        visible: text
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Theme.muted
        font { family: Theme.font; pixelSize: Theme.fontBody }
    }
}
