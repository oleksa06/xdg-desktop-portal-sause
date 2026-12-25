import QtQuick
import Sause.Look

// A field with its name in front.
Item {
    id: root
    property alias label: name.text
    default property alias content: box.data
    readonly property real room: width - box.x  // for the field
    width: parent ? parent.width : 0
    implicitHeight: Theme.control

    Text {
        id: name
        width: Theme.labelWidth
        anchors.verticalCenter: parent.verticalCenter
        horizontalAlignment: Text.AlignRight
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: Theme.muted
        font { family: Theme.font; pixelSize: Theme.fontBody }
    }
    Row { id: box; x: Theme.labelWidth + Theme.gapM; height: parent.height; spacing: Theme.gapS }
}
