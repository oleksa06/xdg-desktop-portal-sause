import QtQuick

// Who is asking, and for what.
Rectangle {
    id: root
    property alias icon: picture.name
    property alias text: question.text
    property alias detail: detail.text
    implicitHeight: Theme.headerHeight
    color: Theme.side

    AppIcon {
        id: picture
        anchors { left: parent.left; leftMargin: Theme.gapL; verticalCenter: parent.verticalCenter }
        size: Theme.headerIcon
    }
    Column {
        anchors { left: picture.right; leftMargin: Theme.gapM; right: parent.right; rightMargin: Theme.gapL; verticalCenter: parent.verticalCenter }
        Text {
            id: question
            objectName: "question"
            width: parent.width
            textFormat: Text.PlainText
            elide: Text.ElideMiddle  // a long name must not push out what is being asked
            color: Theme.text
            font { family: Theme.font; pixelSize: Theme.fontTitle; weight: Font.Medium }
        }
        Text {
            id: detail
            width: parent.width
            visible: text
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            color: Theme.muted
            font { family: Theme.font; pixelSize: Theme.fontSmall }
        }
    }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Theme.hairline; color: Theme.line }
}
