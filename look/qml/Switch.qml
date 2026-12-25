pragma ComponentBehavior: Bound
import QtQuick

// A row of words, one of which is on. The highlight slides between them.
Rectangle {
    id: root
    property list<string> labels
    property int current
    property int cell: Theme.switchWidth  // of one word
    signal picked(int index)

    implicitWidth: labels.length * root.cell + Theme.gapXs
    implicitHeight: Theme.control
    radius: Theme.radiusM
    color: Theme.hover
    border { width: activeFocus ? Theme.focusRing : 0; color: Theme.accent }
    activeFocusOnTab: true
    Keys.onLeftPressed: root.picked(Math.max(0, current - 1))
    Keys.onRightPressed: root.picked(Math.min(labels.length - 1, current + 1))

    Rectangle {
        x: Theme.gapXs / 2 + root.current * root.cell
        anchors.verticalCenter: parent.verticalCenter
        width: root.cell
        height: Theme.control - Theme.gapXs
        radius: Theme.radiusM - Theme.gapXs / 2
        color: Theme.pressed
        Behavior on x { NumberAnimation { duration: Theme.normal; easing.type: Theme.easing } }
    }
    Row {
        x: Theme.gapXs / 2
        Repeater {
            model: root.labels
            Text {
                id: cell
                required property int index
                required property string modelData
                width: root.cell
                height: Theme.control
                text: modelData
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                color: index === root.current ? Theme.text : Theme.muted
                font { family: Theme.font; pixelSize: Theme.fontBody; weight: Font.Medium }
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData
                Accessible.checked: index === root.current
                Accessible.onPressAction: root.picked(index)
                MouseArea { anchors.fill: parent; onClicked: root.picked(cell.index) }
            }
        }
    }
}
