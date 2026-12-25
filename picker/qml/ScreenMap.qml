pragma ComponentBehavior: Bound
import QtQuick
import Sause.Look

// The monitors as they stand beside each other.
Item {
    id: root
    signal accepted()
    activeFocusOnTab: true

    readonly property rect whole: {
        let l = Infinity, t = Infinity, r = -Infinity, b = -Infinity
        for (const m of Picker.monitors) {
            l = Math.min(l, m.area.x); t = Math.min(t, m.area.y)
            r = Math.max(r, m.area.x + m.area.width); b = Math.max(b, m.area.y + m.area.height)
        }
        return Picker.monitors.length ? Qt.rect(l, t, r - l, b - t) : Qt.rect(0, 0, 1, 1)
    }
    readonly property real factor: Math.min(Theme.screenScale, width / whole.width, height / whole.height)

    function step(by) {
        const at = Picker.monitors.findIndex(m => m.key === Picker.chosen)
        const to = at < 0 ? 0 : Math.max(0, Math.min(Picker.monitors.length - 1, at + by))
        if (Picker.monitors.length) Picker.chosen = Picker.monitors[to].key
    }
    Keys.onLeftPressed: step(-1)
    Keys.onUpPressed: step(-1)
    Keys.onRightPressed: step(1)
    Keys.onDownPressed: step(1)

    Item {
        anchors.centerIn: parent
        width: root.whole.width * root.factor
        height: root.whole.height * root.factor

        Repeater {
            model: Picker.monitors
            Rectangle {
                id: screen
                required property var modelData
                readonly property bool chosen: modelData.key === Picker.chosen
                x: (modelData.area.x - root.whole.x) * root.factor + Theme.screenGap / 2
                y: (modelData.area.y - root.whole.y) * root.factor + Theme.screenGap / 2
                width: modelData.area.width * root.factor - Theme.screenGap
                height: modelData.area.height * root.factor - Theme.screenGap
                radius: Theme.radiusL
                color: chosen ? Theme.selected : mouse.containsMouse ? Theme.pressed : Theme.raised
                border { width: chosen ? Theme.focusRing : Theme.hairline; color: chosen ? Theme.accent : Theme.line }
                Accessible.role: Accessible.ListItem
                Accessible.name: modelData.name + ", " + modelData.model + ", " + modelData.detail
                Accessible.selected: chosen
                Accessible.onPressAction: Picker.chosen = modelData.key

                Column {
                    anchors.centerIn: parent
                    width: parent.width - 2 * Theme.gapS
                    spacing: Theme.gapXs
                    ScreenLabel { text: screen.modelData.name; font { pixelSize: Theme.fontTitle; weight: Font.Medium } }
                    ScreenLabel { visible: text && screen.height >= Theme.screenDetails; text: screen.modelData.model; color: Theme.muted }
                    ScreenLabel { visible: screen.height >= Theme.screenDetails; text: screen.modelData.detail; color: Theme.muted }
                }
                MouseArea {
                    id: mouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onPressed: { root.forceActiveFocus(); Picker.chosen = screen.modelData.key }
                    onDoubleClicked: root.accepted()
                }
            }
        }
    }
}
