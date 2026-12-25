import QtQuick
import Sause.Look

Rectangle {
    id: root
    readonly property alias remember: keep.checked
    signal cancelled()
    signal shared()
    implicitHeight: Theme.footerHeight
    color: Theme.side

    Rectangle { width: parent.width; height: Theme.hairline; color: Theme.line }
    CheckRow {
        id: keep
        objectName: "remember"
        anchors { left: parent.left; leftMargin: Theme.gapL; verticalCenter: parent.verticalCenter }
        visible: Picker.canRemember
        text: qsTr("Remember for this app")
    }
    Row {
        anchors { right: parent.right; rightMargin: Theme.gapM; verticalCenter: parent.verticalCenter }
        spacing: Theme.gapS
        TextButton { objectName: "cancel"; text: qsTr("Cancel"); onClicked: root.cancelled() }
        TextButton { objectName: "share"; text: qsTr("Share"); strong: true; enabled: Picker.chosen !== ""; onClicked: root.shared() }
    }
}
