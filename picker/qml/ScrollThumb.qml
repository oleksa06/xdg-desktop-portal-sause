import QtQuick
import QtQuick.Templates as T

// Thin scroll bar that shows up only while scrolling or hovered.
T.ScrollBar {
    id: root
    padding: Theme.gapXs / 2
    minimumSize: Theme.thumbMin / Math.max(1, orientation === Qt.Vertical ? height : width)
    implicitWidth: contentItem.implicitWidth + leftPadding + rightPadding
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    visible: size < 1

    contentItem: Rectangle {
        implicitWidth: Theme.thumbWidth
        implicitHeight: Theme.thumbWidth
        radius: Theme.thumbWidth / 2
        color: Theme.thumb
        opacity: 0
        states: State {
            when: root.active || root.hovered || root.pressed
            PropertyChanges { root.contentItem.opacity: 1 }
        }
        transitions: Transition {
            to: ""
            SequentialAnimation {
                PauseAnimation { duration: Theme.thumbLinger }
                NumberAnimation { property: "opacity"; duration: Theme.normal }
            }
        }
    }
}
