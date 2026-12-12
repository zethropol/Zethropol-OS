import QtQuick
import QtQuick.Layouts

Rectangle {
    id: frame
    objectName: "widgetFrame_" + widgetId

    required property string widgetId
    required property string title
    required property int col
    required property int row
    required property int colSpan
    required property int rowSpan
    required property int minColSpan
    required property int maxColSpan
    required property int minRowSpan
    required property int maxRowSpan
    required property int widgetZOrder
    required property real cellWidth
    required property real cellHeight
    required property var workspaceModel

    property bool interacting: false
    property int previewCol: col
    property int previewRow: row
    property int previewColSpan: colSpan
    property int previewRowSpan: rowSpan

    default property alias contentData: contentHost.data

    x: (interacting ? previewCol : col) * cellWidth
    y: (interacting ? previewRow : row) * cellHeight
    width: (interacting ? previewColSpan : colSpan) * cellWidth
    height: (interacting ? previewRowSpan : rowSpan) * cellHeight
    z: interacting ? 999 : widgetZOrder

    radius: 14
    color: "#080E29"
    border.width: interacting ? 2 : 1
    border.color: interacting ? "#00E5FF" : "#2A448A"
    clip: true
    focus: true

    // Keyboard accessibility: Alt + Arrow keys move widget deterministically on the 12-column grid
    Keys.onPressed: (event) => {
        if (!workspaceModel || !(event.modifiers & Qt.AltModifier)) {
            return
        }
        if (event.key === Qt.Key_Left && col > 0) {
            workspaceModel.moveOrResizeWidgetFromQml(widgetId, col - 1, row, colSpan, rowSpan)
            event.accepted = true
        } else if (event.key === Qt.Key_Right && col + colSpan < 12) {
            workspaceModel.moveOrResizeWidgetFromQml(widgetId, col + 1, row, colSpan, rowSpan)
            event.accepted = true
        } else if (event.key === Qt.Key_Up && row > 0) {
            workspaceModel.moveOrResizeWidgetFromQml(widgetId, col, row - 1, colSpan, rowSpan)
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            workspaceModel.moveOrResizeWidgetFromQml(widgetId, col, row + 1, colSpan, rowSpan)
            event.accepted = true
        }
    }

    function commitPreview() {
        frame.interacting = false
        if (workspaceModel) {
            workspaceModel.moveOrResizeWidgetFromQml(
                widgetId, previewCol, previewRow, previewColSpan, previewRowSpan)
        }
    }

    function clampCol(c, span) {
        return Math.max(0, Math.min(12 - span, c))
    }

    function clampSpan(s, minS, maxS, maxAvail) {
        return Math.max(minS, Math.min(maxS, Math.min(maxAvail, s)))
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Header & drag bar (Orbit Chrome – Neon Navy)
        Rectangle {
            id: headerBar
            Layout.fillWidth: true
            implicitHeight: 34
            color: "#0E173D"
            border.width: 1
            border.color: "#1B2E66"

            MouseArea {
                id: dragArea
                objectName: "dragHandle_" + frame.widgetId
                anchors.fill: parent
                cursorShape: Qt.OpenHandCursor
                property real startX: 0
                property real startY: 0
                property int origCol: 0
                property int origRow: 0

                onPressed: (mouse) => {
                    cursorShape = Qt.ClosedHandCursor
                    startX = mouse.x + frame.x
                    startY = mouse.y + frame.y
                    origCol = frame.col
                    origRow = frame.row
                    frame.previewCol = frame.col
                    frame.previewRow = frame.row
                    frame.previewColSpan = frame.colSpan
                    frame.previewRowSpan = frame.rowSpan
                    frame.interacting = true
                }
                onPositionChanged: (mouse) => {
                    if (!pressed) return
                    const curX = mouse.x + frame.x
                    const curY = mouse.y + frame.y
                    const dCol = Math.round((curX - startX) / Math.max(1, frame.cellWidth))
                    const dRow = Math.round((curY - startY) / Math.max(1, frame.cellHeight))
                    frame.previewCol = frame.clampCol(origCol + dCol, frame.previewColSpan)
                    frame.previewRow = Math.max(0, origRow + dRow)
                }
                onReleased: {
                    cursorShape = Qt.OpenHandCursor
                    frame.commitPreview()
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                spacing: 6

                Text {
                    text: "⋮⋮ " + frame.title
                    textFormat: Text.PlainText
                    color: "#EAF2FF"
                    font.pixelSize: 12
                    font.bold: true
                    Layout.fillWidth: true
                }

                ZethropolButton {
                    objectName: "frontBtn_" + frame.widgetId
                    text: "▲"
                    implicitWidth: 26
                    implicitHeight: 22
                    onClicked: if (frame.workspaceModel) frame.workspaceModel.bringWidgetToFrontFromQml(frame.widgetId)
                }

                ZethropolButton {
                    objectName: "hideBtn_" + frame.widgetId
                    text: "✕"
                    implicitWidth: 26
                    implicitHeight: 22
                    onClicked: if (frame.workspaceModel) frame.workspaceModel.setWidgetVisibleFromQml(frame.widgetId, false)
                }
            }
        }

        // Widget body
        Item {
            id: contentHost
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
        }
    }

    // Helper component for 4 edge + 4 corner resize handles
    component ResizeHandle: MouseArea {
        property bool resizeLeft: false
        property bool resizeRight: false
        property bool resizeTop: false
        property bool resizeBottom: false

        property real startGlobalX: 0
        property real startGlobalY: 0
        property int origCol: 0
        property int origRow: 0
        property int origColSpan: 0
        property int origRowSpan: 0

        onPressed: (mouse) => {
            startGlobalX = mouse.x + x + frame.x
            startGlobalY = mouse.y + y + frame.y
            origCol = frame.col
            origRow = frame.row
            origColSpan = frame.colSpan
            origRowSpan = frame.rowSpan
            frame.previewCol = origCol
            frame.previewRow = origRow
            frame.previewColSpan = origColSpan
            frame.previewRowSpan = origRowSpan
            frame.interacting = true
        }
        onPositionChanged: (mouse) => {
            if (!pressed) return
            const curX = mouse.x + x + frame.x
            const curY = mouse.y + y + frame.y
            const dCol = Math.round((curX - startGlobalX) / Math.max(1, frame.cellWidth))
            const dRow = Math.round((curY - startGlobalY) / Math.max(1, frame.cellHeight))

            let nCol = origCol
            let nRow = origRow
            let nCS = origColSpan
            let nRS = origRowSpan

            if (resizeRight) {
                nCS = frame.clampSpan(origColSpan + dCol, frame.minColSpan, frame.maxColSpan, 12 - origCol)
            }
            if (resizeLeft) {
                const maxShift = origColSpan - frame.minColSpan
                const minShift = Math.max(-origCol, origColSpan - frame.maxColSpan)
                const shift = Math.max(minShift, Math.min(maxShift, dCol))
                nCol = origCol + shift
                nCS = origColSpan - shift
            }
            if (resizeBottom) {
                nRS = frame.clampSpan(origRowSpan + dRow, frame.minRowSpan, frame.maxRowSpan, 24)
            }
            if (resizeTop) {
                const maxShift = origRowSpan - frame.minRowSpan
                const minShift = Math.max(-origRow, origRowSpan - frame.maxRowSpan)
                const shift = Math.max(minShift, Math.min(maxShift, dRow))
                nRow = origRow + shift
                nRS = origRowSpan - shift
            }

            frame.previewCol = nCol
            frame.previewRow = nRow
            frame.previewColSpan = nCS
            frame.previewRowSpan = nRS
        }
        onReleased: frame.commitPreview()
    }

    // 4 Edges
    ResizeHandle {
        objectName: "resizeLeft_" + frame.widgetId
        anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
        anchors.topMargin: 10; anchors.bottomMargin: 10; width: 6
        cursorShape: Qt.SizeHorCursor; resizeLeft: true
    }
    ResizeHandle {
        objectName: "resizeRight_" + frame.widgetId
        anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
        anchors.topMargin: 10; anchors.bottomMargin: 10; width: 6
        cursorShape: Qt.SizeHorCursor; resizeRight: true
    }
    ResizeHandle {
        objectName: "resizeTop_" + frame.widgetId
        anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right
        anchors.leftMargin: 10; anchors.rightMargin: 10; height: 6
        cursorShape: Qt.SizeVerCursor; resizeTop: true
    }
    ResizeHandle {
        objectName: "resizeBottom_" + frame.widgetId
        anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right
        anchors.leftMargin: 10; anchors.rightMargin: 10; height: 6
        cursorShape: Qt.SizeVerCursor; resizeBottom: true
    }

    // 4 Corners
    ResizeHandle {
        objectName: "resizeTopLeft_" + frame.widgetId
        anchors.left: parent.left; anchors.top: parent.top; width: 10; height: 10
        cursorShape: Qt.SizeFDiagCursor; resizeLeft: true; resizeTop: true
    }
    ResizeHandle {
        objectName: "resizeTopRight_" + frame.widgetId
        anchors.right: parent.right; anchors.top: parent.top; width: 10; height: 10
        cursorShape: Qt.SizeBDiagCursor; resizeRight: true; resizeTop: true
    }
    ResizeHandle {
        objectName: "resizeBottomLeft_" + frame.widgetId
        anchors.left: parent.left; anchors.bottom: parent.bottom; width: 10; height: 10
        cursorShape: Qt.SizeBDiagCursor; resizeLeft: true; resizeBottom: true
    }
    ResizeHandle {
        objectName: "resizeBottomRight_" + frame.widgetId
        anchors.right: parent.right; anchors.bottom: parent.bottom; width: 10; height: 10
        cursorShape: Qt.SizeFDiagCursor; resizeRight: true; resizeBottom: true
    }
}
