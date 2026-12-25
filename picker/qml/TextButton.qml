import QtQuick

Rectangle {
    id: root
    property alias text: label.text
    property bool strong  // the main one
    property string tail  // an icon behind the text
    property bool danger  // and it cannot be taken back
    signal clicked()
    activeFocusOnTab: true

    implicitWidth: label.implicitWidth + 2 * Theme.gapM + (tail ? Theme.compactIcon + Theme.gapXs : 0)
    width: implicitWidth
    height: Theme.control
    radius: Theme.radiusM
    opacity: enabled ? 1 : Theme.disabled
    color: strong ? (danger ? Theme.danger : Theme.accent) : mouse.pressed ? Theme.pressed : mouse.containsMouse ? Theme.hover : Theme.clear
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: clicked()
    Keys.onReturnPressed: (e) => { if (!e.isAutoRepeat) clicked() }
    Keys.onEnterPressed: (e) => { if (!e.isAutoRepeat) clicked() }
    Keys.onSpacePressed: (e) => { if (!e.isAutoRepeat) clicked() }

    Rectangle {
        // Outside the button, so it shows on the coloured ones as well.
        anchors { fill: parent; margins: -Theme.focusRing - Theme.hairline }
        visible: root.activeFocus
        radius: root.radius + Theme.focusRing + Theme.hairline
        color: Theme.clear
        border { width: Theme.focusRing; color: root.danger ? Theme.danger : Theme.accent }
    }
    Text {
        id: label
        anchors { centerIn: parent; horizontalCenterOffset: end.visible ? -(end.width + Theme.gapXs) / 2 : 0 }
        width: Math.min(implicitWidth, root.width - (root.implicitWidth - implicitWidth))
        elide: Text.ElideRight
        textFormat: Text.PlainText
        color: root.strong ? Theme.accentInk : Theme.text
        font { family: Theme.font; pixelSize: Theme.fontBody; weight: Font.Medium }
    }
    Icon {
        id: end
        anchors { left: label.right; leftMargin: Theme.gapXs; verticalCenter: parent.verticalCenter }
        visible: root.tail !== ""
        name: root.tail
        size: Theme.compactIcon
        color: Theme.muted
    }
    MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; onClicked: root.clicked() }
}
