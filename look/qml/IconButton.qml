import QtQuick

Rectangle {
    id: root
    property alias icon: glyph.name
    property alias glyphSize: glyph.size
    readonly property alias hovered: mouse.containsMouse
    property string label  // for assistive technology
    signal clicked()

    width: Theme.control
    height: Theme.control
    radius: Theme.radiusM
    opacity: enabled ? 1 : Theme.disabled
    color: mouse.pressed ? Theme.pressed : mouse.containsMouse ? Theme.hover : Theme.clear
    Behavior on color { ColorAnimation { duration: Theme.quick } }

    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: clicked()

    Icon { id: glyph; anchors.centerIn: parent }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: root.clicked()
    }
}
