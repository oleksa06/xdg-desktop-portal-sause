pragma Singleton
import QtQuick

// Design tokens, taken from preview/qml/Theme.qml of Filer. Components hold no
// colours, sizes or durations of their own: everything comes from here.
QtObject {
    id: root
    readonly property var p: PaletteSource.colors

    // colours
    readonly property bool dark: !p.light
    readonly property color bg: p.bg             // content
    readonly property color side: p.side         // header and footer
    readonly property color raised: p.raised     // controls above content
    readonly property color text: p.text
    readonly property color muted: p.muted
    readonly property color accent: p.accent
    readonly property color accentInk: p.accentInk
    readonly property color selected: p.selected
    readonly property color danger: p.danger
    readonly property color hover: p.hover
    readonly property color pressed: p.pressed
    readonly property color line: p.line
    readonly property color thumb: p.thumb
    readonly property color clear: "transparent"
    readonly property color menu: Qt.tint(raised, hover)  // above other controls
    readonly property real disabled: 0.35

    // type
    readonly property string font: "SF Pro Text"
    readonly property int fontSmall: 12
    readonly property int fontBody: 13
    readonly property int fontTitle: 15
    readonly property real lineTight: 1.05

    // spacing
    readonly property int gapXs: 4
    readonly property int gapS: 8
    readonly property int gapM: 12
    readonly property int gapL: 20

    // shape
    readonly property int radiusM: 8
    readonly property int radiusL: 12

    // controls
    readonly property int control: 30            // height of buttons and fields
    readonly property int glyph: 17
    readonly property int glyphLarge: 44         // line icons in empty states
    readonly property int compactIcon: 16
    readonly property int rowIcon: 20
    readonly property real stroke: 1.6
    readonly property int hairline: 1
    readonly property int focusRing: 2
    readonly property int thumbWidth: 6
    readonly property int thumbMin: 36

    // window
    readonly property int windowWidth: 720
    readonly property int windowHeight: 520
    readonly property int windowMinWidth: 380
    readonly property int windowMinHeight: 320
    readonly property int headerHeight: 60
    readonly property int headerIcon: 32
    readonly property int footerHeight: 52
    readonly property int switchWidth: 92        // of one side of the switch
    readonly property int searchWidth: 240
    readonly property int noteWidth: 340

    readonly property int menuWidth: 220
    readonly property int menuRow: 28
    readonly property int menuMaxHeight: 260

    // tiles
    readonly property int tilePad: 12            // around the icon, inside its plate
    readonly property int tileIcon: 64
    readonly property int tileText: 36           // two lines of a title
    readonly property int tileWidth: 156         // the least

    // screens
    readonly property int screenGap: 8           // between two that touch
    readonly property real screenScale: 0.14     // the most, or a single one would fill the window
    readonly property int screenDetails: 84      // narrower ones show only their name

    // printing
    readonly property int sheetPane: 272         // the side with the drawing of the paper
    readonly property int sheetSize: 226         // its longer side
    readonly property int sheetMargin: 18
    readonly property int sheetGap: 8
    readonly property int sheetLine: 4
    readonly property int sheetRadius: 3
    readonly property color sheet: dark ? "#e9e9e9" : "#ffffff"
    readonly property color sheetInk: "#a9a9a9"
    readonly property color sheetFaint: "#c9c9c9"
    readonly property int labelWidth: 100        // before a field
    readonly property int switchNarrow: 74       // of one side, when there are many

    // motion
    readonly property int quick: 120
    readonly property int normal: 180
    readonly property int spin: 900
    readonly property int loadingDelay: 250      // do not flash a spinner
    readonly property int thumbLinger: 700
    readonly property int easing: Easing.OutCubic
}
