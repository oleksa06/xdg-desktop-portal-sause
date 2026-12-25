import QtQuick
import Sause.Look

Rectangle {
    id: root
    signal accepted()
    function start() { line.forceActiveFocus(); line.selectAll() }
    implicitHeight: Theme.control
    radius: Theme.radiusM
    color: Theme.bg
    border {
        width: line.activeFocus ? Theme.focusRing : Theme.hairline
        color: line.text && !Job.rangeFits ? Theme.danger : line.activeFocus ? Theme.accent : Theme.line
    }
    Text {
        anchors.fill: line
        visible: !line.text
        verticalAlignment: Text.AlignVCenter
        text: qsTr("1-3, 5")
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: Theme.muted
        font: line.font
    }
    TextInput {
        id: line
        objectName: "range"
        anchors { fill: parent; leftMargin: Theme.gapS; rightMargin: Theme.gapS }
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        activeFocusOnTab: true
        selectByMouse: true
        text: Job.range
        color: Theme.text
        selectionColor: Theme.accent
        selectedTextColor: Theme.accentInk
        font { family: Theme.font; pixelSize: Theme.fontBody }
        Accessible.name: qsTr("Pages, for example 1-3, 5")
        onTextEdited: Job.range = text
        onAccepted: root.accepted()
    }
}
