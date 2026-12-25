pragma ComponentBehavior: Bound
import QtQuick
import Sause.Look

Window {
    id: win
    readonly property bool both: Picker.wantsWindows && Picker.wantsMonitors
    property bool screens: !Picker.wantsWindows
    readonly property Item list: screens ? map : grid
    // Whoever was just typing elsewhere must not agree by accident: Enter counts
    // only after the window has been in front for a moment.
    property bool awake: false
    Timer { interval: Picker.wakeAfter; running: win.active && !win.awake; onTriggered: win.awake = true }

    function share() {
        if (Picker.share(footer.remember)) close()
    }
    // Enter: without a choice it chooses the first one found, and only the next one shares.
    function enter() {
        if (!awake) return
        if (Picker.chosen) share()
        else if (!screens && Picker.search) Picker.chosen = Picker.windowAt(0)
    }
    function show(index) {
        const next = index === 1
        if (next === screens) return
        screens = next
        Picker.chosen = ""  // nothing that is out of sight
        list.forceActiveFocus()
    }

    width: Theme.windowWidth
    height: Theme.windowHeight
    minimumWidth: Theme.windowMinWidth
    minimumHeight: Theme.windowMinHeight
    visible: true
    title: qsTr("Share Your Screen")
    color: Theme.bg
    Component.onCompleted: list.forceActiveFocus()

    AskHeader { id: header; icon: Picker.askerIcon; text: Picker.question; anchors { left: parent.left; right: parent.right; top: parent.top } }

    Item {
        id: tools
        anchors { left: parent.left; right: parent.right; top: header.bottom; margins: Theme.gapM }
        height: visible ? Theme.control : 0
        visible: win.both || !win.screens
        Switch {
            id: kinds
            objectName: "kinds"
            visible: win.both
            labels: [qsTr("Windows"), qsTr("Screens")]
            current: win.screens ? 1 : 0
            onPicked: (index) => win.show(index)
        }
        SearchField {
            id: search
            anchors { right: parent.right; left: win.both ? kinds.right : parent.left; leftMargin: win.both ? Math.max(Theme.gapM, tools.width - kinds.width - Theme.searchWidth) : 0 }
            visible: !win.screens
            onDone: win.enter()
            onListWanted: { grid.forceActiveFocus(); if (!Picker.chosen) grid.step(0) }
            onCancelled: win.close()
        }
    }

    FocusScope {
        id: content
        anchors { left: parent.left; right: parent.right; top: tools.bottom; bottom: footer.top; topMargin: Theme.gapS }
        focus: true
        Keys.onPressed: (e) => {
            if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter) {
                if (!e.isAutoRepeat) win.enter()
            } else if (e.key === Qt.Key_Escape) {
                if (Picker.search) search.clear(); else win.close()
            } else if (e.key === Qt.Key_Backspace && Picker.search && !win.screens) {
                search.input.forceActiveFocus()
            } else if (!win.screens && !(e.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) && Picker.isTyping(e.text)) {
                search.type(e.text)
            } else return
            e.accepted = true
        }
        WindowGrid {
            id: grid
            objectName: "grid"
            anchors { fill: parent; leftMargin: Theme.gapM; rightMargin: Theme.gapM }
            visible: !win.screens && Picker.state !== Picker.Lost
            onAccepted: win.share()
        }
        ScreenMap {
            id: map
            objectName: "map"
            anchors { fill: parent; margins: Theme.gapL }
            visible: win.screens && Picker.state !== Picker.Lost
            onAccepted: win.share()
        }
        StateNote {
            objectName: "note"
            readonly property bool empty: win.screens ? !Picker.monitors.length : !grid.count
            anchors.centerIn: parent
            visible: Picker.state === Picker.Lost || Picker.state === Picker.Ready && empty
            icon: Picker.state === Picker.Lost ? "alert" : Picker.search && !win.screens ? "search" : win.screens ? "desktop" : "window"
            title: Picker.state === Picker.Lost ? qsTr("niri does not answer")
                 : win.screens ? qsTr("No screens")
                 : Picker.search ? qsTr("Nothing found for “%1”").arg(Picker.search) : qsTr("No open windows")
            detail: Picker.state === Picker.Lost ? qsTr("Nothing can be shared right now. Close this window and try again.")
                  : !win.screens && !Picker.search && Picker.wantsMonitors ? qsTr("You can share a whole screen instead.") : ""
        }
    }

    Footer {
        id: footer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        onCancelled: win.close()
        onShared: win.share()
        Keys.onEscapePressed: win.close()
    }
}
