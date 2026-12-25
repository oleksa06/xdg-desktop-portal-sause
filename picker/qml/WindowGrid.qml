pragma ComponentBehavior: Bound
import QtQuick
import Sause.Look

// The windows as tiles. What is chosen is known by its key, so it stays the
// same window when others come and go.
GridView {
    id: view
    readonly property int columns: Math.max(1, Math.floor(width / Theme.tileWidth))
    signal accepted()

    function step(by) {
        const at = Picker.rowOf(Picker.chosen)
        const to = at < 0 ? 0 : at + by
        if (to < 0 || to >= count) {
            // Down from the last but one line, where nothing is right below.
            if (by !== columns || Math.floor(at / columns) >= Math.floor((count - 1) / columns)) return
            Picker.chosen = Picker.windowAt(count - 1)
        } else Picker.chosen = Picker.windowAt(to)
        positionViewAtIndex(Picker.rowOf(Picker.chosen), GridView.Contain)
    }

    model: Picker.windows
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    activeFocusOnTab: true
    topMargin: Theme.gapXs
    bottomMargin: Theme.gapM
    cellWidth: Math.floor(width / columns)
    cellHeight: Theme.tileIcon + 2 * Theme.tilePad + Theme.gapS + Theme.tileText + Theme.gapS
    keyNavigationEnabled: false  // it would move an index, not the choice

    Keys.onLeftPressed: step(-1)
    Keys.onRightPressed: step(1)
    Keys.onUpPressed: step(-columns)
    Keys.onDownPressed: step(columns)

    ScrollThumb.vertical: ScrollThumb { parent: view.parent; anchors { top: view.top; bottom: view.bottom; right: parent.right } }

    delegate: Item {
        id: tile
        required property string windowId
        required property string title
        required property string program
        required property string iconName
        readonly property string key: "window:" + windowId
        readonly property bool chosen: key === Picker.chosen
        width: view.cellWidth
        height: view.cellHeight
        Accessible.role: Accessible.ListItem
        Accessible.name: program === title ? title : title + ", " + program
        Accessible.selected: chosen
        Accessible.onPressAction: Picker.chosen = key

        // One shape holds the icon and the title.
        Rectangle {
            anchors { fill: parent; leftMargin: Theme.gapXs; rightMargin: Theme.gapXs; bottomMargin: Theme.gapS }
            radius: Theme.radiusL
            color: tile.chosen ? Theme.selected : mouse.containsMouse ? Theme.hover : Theme.clear
            border { width: tile.chosen ? Theme.focusRing : 0; color: Theme.accent }
        }
        AppIcon {
            id: icon
            anchors { top: parent.top; topMargin: Theme.tilePad; horizontalCenter: parent.horizontalCenter }
            name: tile.iconName
        }
        Text {
            anchors { top: icon.bottom; topMargin: Theme.gapS; horizontalCenter: parent.horizontalCenter }
            width: parent.width - 2 * Theme.gapM
            text: tile.title
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            lineHeight: Theme.lineTight
            color: Theme.text
            font { family: Theme.font; pixelSize: Theme.fontBody }
        }
        MouseArea {
            id: mouse
            anchors { fill: parent; bottomMargin: Theme.gapS }
            hoverEnabled: true
            onPressed: { view.forceActiveFocus(); Picker.chosen = tile.key }
            onDoubleClicked: if (tile.chosen) view.accepted()
        }
    }
}
