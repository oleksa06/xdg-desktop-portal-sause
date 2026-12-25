import QtQuick
import QtQuick.Shapes

// Line icons on a 24-unit grid.
Item {
    id: root
    property string name
    property color color: Theme.text
    property real size: Theme.glyph
    width: size
    height: size

    readonly property var paths: ({
        "close":    "M6.5 6.5 L17.5 17.5 M17.5 6.5 L6.5 17.5",
        "check":    "M5.5 12.5 L10 17 L18.5 7.5",
        "open":     "M10 5.5 H5.5 V18.5 H18.5 V14 M13.5 5 H19 V10.5 M19 5 L11 13",
        "desktop":  "M4 5.5 h16 v10.5 h-16 z M9 19.5 h6 M12 16 v3.5",
        "window":   "M4 5 h16 v14 h-16 z M4 9 h16 M6.6 7 h0.01 M8.8 7 h0.01",
        "file":     "M7 3.5 h7 l4 4 v13 h-11 z M14 3.5 v4 h4",
        "down":     "M6 9.5 L12 15.5 L18 9.5",
        "search":   "M10.5 4.5 a6 6 0 1 0 0.01 0 M15 15 L19.5 19.5",
        "alert":    "M12 3.5 a8.5 8.5 0 1 0 0.01 0 M12 8 v5 M12 16 h0.01",
        "spinner":  "M12 4 a8 8 0 0 1 8 8"
    })

    Shape {
        width: 24
        height: 24
        scale: root.size / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: root.color
            strokeWidth: Theme.stroke * 24 / root.size
            fillColor: Theme.clear
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: root.paths[root.name] ?? "" }
        }
    }
}
