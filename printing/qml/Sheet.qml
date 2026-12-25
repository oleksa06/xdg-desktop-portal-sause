pragma ComponentBehavior: Bound
import QtQuick
import Sause.Look

// A drawing of the paper. The document itself is not known yet: programs make
// it only after this window.
Rectangle {
    id: root
    readonly property size paper: Job.paperSize
    readonly property real factor: Theme.sheetSize / Math.max(paper.width, paper.height, 1)
    readonly property int count: Number(Job.perSheetChoices[Job.perSheet])
    // More columns than lines on a wide sheet, and the other way round.
    readonly property int most: Math.ceil(Math.sqrt(count))
    readonly property int least: Math.ceil(count / most)
    readonly property int columns: Job.wide ? most : least
    readonly property int lines: Job.wide ? least : most

    width: (Job.wide ? paper.height : paper.width) * factor
    height: (Job.wide ? paper.width : paper.height) * factor
    radius: Theme.sheetRadius
    color: Theme.sheet
    border { width: Theme.hairline; color: Theme.line }
    Accessible.role: Accessible.Graphic
    Accessible.name: Job.summary
    Behavior on width { NumberAnimation { duration: Theme.normal; easing.type: Theme.easing } }
    Behavior on height { NumberAnimation { duration: Theme.normal; easing.type: Theme.easing } }

    Grid {
        id: grid
        anchors { fill: parent; margins: root.count > 1 ? Theme.sheetGap : Theme.sheetMargin }
        columns: root.columns
        spacing: Theme.sheetGap
        Repeater {
            model: root.count
            Rectangle {
                id: page
                width: (grid.width - (root.columns - 1) * grid.spacing) / root.columns
                height: (grid.height - (root.lines - 1) * grid.spacing) / root.lines
                color: Theme.clear
                border { width: root.count > 1 ? Theme.hairline : 0; color: Theme.sheetFaint }
                Column {
                    id: lines
                    anchors { fill: parent; margins: root.count > 1 ? Theme.sheetLine : 0 }
                    spacing: root.count > 4 ? Theme.sheetLine : Theme.sheetGap
                    readonly property int step: Theme.sheetLine + spacing
                    Rectangle { width: parent.width * 0.55; height: root.count > 4 ? Theme.sheetLine : 2 * Theme.sheetLine; radius: height / 4; color: Theme.sheetInk }
                    Repeater {
                        model: Math.max(0, Math.min(12, Math.floor((lines.height - 3 * Theme.sheetLine) / lines.step)))
                        Rectangle {
                            required property int index
                            width: lines.width * [1, 0.94, 0.98, 0.6, 1, 0.9, 0.97, 0.45, 1, 0.95, 0.92, 0.3][index]
                            height: Theme.sheetLine
                            radius: height / 2
                            color: Theme.sheetFaint
                        }
                    }
                }
            }
        }
    }
}
