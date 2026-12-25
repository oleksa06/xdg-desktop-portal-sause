import QtQuick
import Sause.Look

Window {
    id: win
    // The drawing gives way before the settings do.
    readonly property bool narrow: width < 2 * Theme.sheetPane
    function save() {
        if (Job.agree()) close()
    }

    width: Theme.windowWidth
    height: Theme.windowHeight
    minimumWidth: Theme.windowMinWidth
    minimumHeight: Theme.windowMinHeight
    visible: true
    title: qsTr("Print")
    color: Theme.bg

    AskHeader {
        id: header
        anchors { left: parent.left; right: parent.right; top: parent.top }
        icon: Job.askerIcon
        text: Job.question
        detail: Job.document
    }

    FocusScope {
        id: content
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom }
        focus: true
        Keys.onEscapePressed: win.close()
        Keys.onReturnPressed: (e) => { if (!e.isAutoRepeat) win.save() }
        Keys.onEnterPressed: (e) => { if (!e.isAutoRepeat) win.save() }

        Rectangle {
            id: pane
            anchors { left: parent.left; top: parent.top; bottom: footer.top }
            width: win.narrow ? 0 : Theme.sheetPane
            visible: !win.narrow
            color: Theme.side
            Sheet { anchors { centerIn: parent; verticalCenterOffset: -Theme.gapM } }
            Text {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.gapL }
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                elide: Text.ElideRight
                text: Job.summary
                color: Theme.muted
                font { family: Theme.font; pixelSize: Theme.fontSmall }
            }
            Rectangle { anchors.right: parent.right; width: Theme.hairline; height: parent.height; color: Theme.line }
        }

        Column {
            anchors { left: pane.right; right: parent.right; top: parent.top; margins: Theme.gapL; leftMargin: win.narrow ? Theme.gapS : Theme.gapM }
            spacing: Theme.gapM

            FormRow {
                label: qsTr("Destination")
                Icon { anchors.verticalCenter: parent.verticalCenter; name: "file"; color: Theme.muted }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: Job.destination
                    textFormat: Text.PlainText
                    color: Theme.text
                    font { family: Theme.font; pixelSize: Theme.fontBody }
                }
            }
            FormRow {
                id: pagesRow
                label: qsTr("Pages")
                Switch {
                    objectName: "pages"
                    labels: Job.pageChoices
                    cell: labels.length > 2 ? Math.min(Theme.switchNarrow, (pagesRow.room - Theme.gapXs) / labels.length) : Theme.switchWidth
                    current: Job.pages
                    onPicked: (index) => {
                        Job.pages = index
                        if (Job.rangeWanted) range.start()
                    }
                }
            }
            FormRow {
                id: rangeRow
                visible: Job.rangeWanted
                RangeField { id: range; width: rangeRow.room; onAccepted: win.save() }
            }
            FormRow {
                id: paperRow
                label: qsTr("Paper")
                Drop {
                    objectName: "paper"
                    width: paperRow.room
                    model: Job.papers
                    currentIndex: Job.paper
                    onActivated: (index) => Job.paper = index
                }
            }
            FormRow {
                label: qsTr("Orientation")
                Switch {
                    objectName: "orientation"
                    labels: [qsTr("Portrait"), qsTr("Landscape")]
                    current: Job.wide ? 1 : 0
                    onPicked: (index) => Job.wide = index === 1
                }
            }
            FormRow {
                id: perRow
                label: qsTr("Pages per sheet")
                Drop {
                    objectName: "perSheet"
                    width: Math.min(perRow.room, Theme.switchWidth)
                    model: Job.perSheetChoices
                    currentIndex: Job.perSheet
                    onActivated: (index) => Job.perSheet = index
                }
            }
        }

        Rectangle {
            id: footer
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: Theme.footerHeight
            color: Theme.side
            Rectangle { width: parent.width; height: Theme.hairline; color: Theme.line }
            Text {
                anchors { left: parent.left; leftMargin: Theme.gapL; right: buttons.left; rightMargin: Theme.gapM; verticalCenter: parent.verticalCenter }
                objectName: "hint"
                visible: Job.rangeWanted && Job.range !== "" && !Job.rangeFits
                text: qsTr("Write pages like 1-3, 5")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: Theme.danger
                font { family: Theme.font; pixelSize: Theme.fontBody }
            }
            Row {
                id: buttons
                anchors { right: parent.right; rightMargin: Theme.gapM; verticalCenter: parent.verticalCenter }
                spacing: Theme.gapS
                TextButton { objectName: "cancel"; text: qsTr("Cancel"); onClicked: win.close() }
                TextButton { objectName: "save"; text: qsTr("Save…"); strong: true; enabled: Job.rangeFits; onClicked: win.save() }
            }
        }
    }
}
