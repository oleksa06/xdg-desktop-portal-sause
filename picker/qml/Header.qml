import QtQuick

// Who is asking.
Rectangle {
    implicitHeight: Theme.headerHeight
    color: Theme.side

    AppIcon {
        id: icon
        anchors { left: parent.left; leftMargin: Theme.gapL; verticalCenter: parent.verticalCenter }
        size: Theme.headerIcon
        name: Picker.askerIcon
    }
    Text {
        objectName: "question"
        anchors { left: icon.right; leftMargin: Theme.gapM; right: parent.right; rightMargin: Theme.gapL; verticalCenter: parent.verticalCenter }
        text: Picker.question
        textFormat: Text.PlainText
        elide: Text.ElideMiddle  // a long name must not push out what is being asked
        color: Theme.text
        font { family: Theme.font; pixelSize: Theme.fontTitle; weight: Font.Medium }
    }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Theme.hairline; color: Theme.line }
}
