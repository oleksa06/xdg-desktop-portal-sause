import QtQuick

// The icon of a program, or a plain window if it has none.
Item {
    id: root
    property string name
    property int size: Theme.tileIcon
    implicitWidth: size
    implicitHeight: size

    Image {
        id: picture
        anchors.fill: parent
        source: root.name ? "image://icon/" + Picker.hex(root.name) : ""
        sourceSize: Qt.size(root.size * Screen.devicePixelRatio, root.size * Screen.devicePixelRatio)
        mipmap: true
        fillMode: Image.PreserveAspectFit
    }
    Icon {
        anchors.centerIn: parent
        visible: picture.status !== Image.Ready
        name: "window"
        size: root.size
        color: Theme.muted
    }
}
