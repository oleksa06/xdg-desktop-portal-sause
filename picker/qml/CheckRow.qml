import QtQuick

Item {
    id: root
    property alias text: label.text
    property bool checked
    activeFocusOnTab: true
    Keys.onSpacePressed: (e) => { if (!e.isAutoRepeat) checked = !checked }
    implicitWidth: label.x + label.width
    implicitHeight: Theme.rowIcon
    Accessible.role: Accessible.CheckBox
    Accessible.name: text
    Accessible.checked: checked
    Accessible.onPressAction: checked = !checked

    Rectangle {
        id: box
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.compactIcon
        height: width
        radius: Theme.gapXs
        color: root.checked ? Theme.accent : Theme.clear
        border { width: root.activeFocus ? Theme.focusRing : Theme.hairline; color: root.activeFocus || root.checked ? Theme.accent : Theme.muted }
        Icon { anchors.centerIn: parent; name: "check"; size: Theme.fontSmall; visible: root.checked; color: Theme.accentInk }
    }
    Text {
        id: label
        anchors { left: box.right; leftMargin: Theme.gapS; verticalCenter: parent.verticalCenter }
        textFormat: Text.PlainText
        color: Theme.text
        font { family: Theme.font; pixelSize: Theme.fontBody }
    }
    MouseArea { anchors.fill: parent; onClicked: root.checked = !root.checked }
}
