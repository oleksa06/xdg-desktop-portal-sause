pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// One of several, in a list that opens below.
T.ComboBox {
    id: root
    implicitHeight: Theme.control
    implicitWidth: Theme.menuWidth
    leftPadding: Theme.gapM
    rightPadding: Theme.control
    Accessible.name: displayText

    background: Rectangle {
        radius: Theme.radiusM
        color: root.down || root.popup.visible ? Theme.pressed : Theme.raised
        border { width: root.activeFocus ? Theme.focusRing : Theme.hairline; color: root.activeFocus ? Theme.accent : Theme.line }
    }
    contentItem: Text {
        text: root.displayText
        textFormat: Text.PlainText
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        color: Theme.text
        font { family: Theme.font; pixelSize: Theme.fontBody }
    }
    indicator: Icon {
        x: root.width - width - Theme.gapS
        y: (root.height - height) / 2
        name: "down"
        size: Theme.compactIcon
        color: Theme.muted
    }
    delegate: T.ItemDelegate {
        id: row
        required property int index
        required property string modelData
        width: ListView.view ? ListView.view.width : 0
        height: Theme.menuRow
        highlighted: root.highlightedIndex === index
        Accessible.name: modelData
        background: Rectangle { radius: Theme.radiusM - Theme.gapXs / 2; color: row.highlighted ? Theme.pressed : Theme.clear }
        contentItem: Text {
            leftPadding: Theme.gapS
            text: row.modelData
            textFormat: Text.PlainText
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            color: Theme.text
            font { family: Theme.font; pixelSize: Theme.fontBody }
        }
        Icon {
            anchors { right: parent.right; rightMargin: Theme.gapS; verticalCenter: parent.verticalCenter }
            visible: root.currentIndex === row.index
            name: "check"
            size: Theme.compactIcon
            color: Theme.muted
        }
    }
    popup: T.Popup {
        y: root.height + Theme.gapXs
        width: root.width
        height: Math.min(contentItem.implicitHeight + 2 * Theme.gapXs, Theme.menuMaxHeight)
        margins: Theme.gapS  // stays inside the window
        padding: Theme.gapXs
        background: Rectangle { radius: Theme.radiusM; color: Theme.menu; border { width: Theme.hairline; color: Theme.line } }
        contentItem: ListView {
            implicitHeight: contentHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
        }
    }
}
