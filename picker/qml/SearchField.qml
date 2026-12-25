import QtQuick
import Sause.Look

// Narrows the windows while one types.
Rectangle {
    id: root
    property alias input: line
    signal done()                // Enter
    signal listWanted()                // the arrows go on in the list
    signal cancelled()

    // Typed while the list had the focus.
    function type(text) {
        line.forceActiveFocus()
        line.insert(line.length, text)
        Picker.search = line.text
    }
    function clear() {
        line.clear()
        Picker.search = ""
    }

    implicitWidth: Theme.searchWidth
    implicitHeight: Theme.control
    radius: Theme.radiusM
    color: Theme.raised
    border { width: line.activeFocus ? Theme.focusRing : Theme.hairline; color: line.activeFocus ? Theme.accent : Theme.line }

    Icon {
        id: glyph
        x: Theme.gapS
        anchors.verticalCenter: parent.verticalCenter
        name: "search"
        size: Theme.compactIcon
        color: Theme.muted
    }
    Text {
        anchors.fill: line
        visible: !line.text
        verticalAlignment: Text.AlignVCenter
        text: qsTr("Type to search")
        textFormat: Text.PlainText
        elide: Text.ElideRight
        color: Theme.muted
        font: line.font
    }
    TextInput {
        id: line
        objectName: "search"
        anchors { left: glyph.right; right: clear.left; top: parent.top; bottom: parent.bottom; leftMargin: Theme.gapS; rightMargin: Theme.gapXs }
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        activeFocusOnTab: true
        selectByMouse: true
        color: Theme.text
        selectionColor: Theme.accent
        selectedTextColor: Theme.accentInk
        font { family: Theme.font; pixelSize: Theme.fontBody }
        Accessible.name: qsTr("Search")
        onTextEdited: Picker.search = text
        Keys.onReturnPressed: (e) => { if (!e.isAutoRepeat) root.done() }
        Keys.onEnterPressed: (e) => { if (!e.isAutoRepeat) root.done() }
        Keys.onEscapePressed: { if (text) root.clear(); else root.cancelled() }
        Keys.onDownPressed: root.listWanted()
    }
    IconButton {
        id: clear
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        visible: line.text !== ""
        icon: "close"
        glyphSize: Theme.compactIcon
        label: qsTr("Clear Search")
        onClicked: root.clear()
    }
}
