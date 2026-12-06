import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root
    objectName: "zepicaTaskProgressBar"

    property bool busy: false
    property string taskId: ""
    property string taskState: ""
    property int progress: 0

    signal cancelRequested()

    readonly property int clampedProgress: Math.max(0, Math.min(100, progress))
    readonly property string lowerState: taskState.toLowerCase()
    readonly property color statusBorderColor: {
        if (lowerState === "failed" || lowerState === "timedout") return ZepicaTheme.error
        if (lowerState === "cancelled") return ZepicaTheme.warning
        if (lowerState === "succeeded") return ZepicaTheme.success
        return busy ? ZepicaTheme.accentPrimary : ZepicaTheme.borderSubtle
    }

    visible: busy || taskState.length > 0
    implicitHeight: contentCol.implicitHeight + ZepicaTheme.spacingMd * 2
    radius: ZepicaTheme.radiusMd
    color: ZepicaTheme.bgSurfaceSecondary
    border.width: 1
    border.color: statusBorderColor

    ColumnLayout {
        id: contentCol
        anchors.fill: parent
        anchors.margins: ZepicaTheme.spacingMd
        spacing: ZepicaTheme.spacingSm

        RowLayout {
            Layout.fillWidth: true
            spacing: ZepicaTheme.spacingSm

            Text {
                objectName: "zepicaTaskStateLabel"
                Layout.fillWidth: true
                text: {
                    const stateLabel = root.taskState.length > 0 ? root.taskState : (root.busy ? "running" : "idle")
                    const idSuffix = root.taskId.length > 0 ? (" • " + root.taskId.slice(0, 8)) : ""
                    return "Görev: " + stateLabel + idSuffix
                }
                textFormat: Text.PlainText
                color: ZepicaTheme.textPrimary
                font.pixelSize: 12
                font.bold: true
                elide: Text.ElideRight
            }

            Text {
                objectName: "zepicaTaskPercentLabel"
                text: root.clampedProgress + "%"
                textFormat: Text.PlainText
                color: ZepicaTheme.accentPrimary
                font.pixelSize: 12
                font.bold: true
            }

            ZethropolButton {
                objectName: "zepicaCancelTaskButton"
                visible: root.busy
                enabled: root.busy
                text: "İptal Et"
                tone: "danger"
                implicitHeight: 28
                leftPadding: 10
                rightPadding: 10
                onClicked: root.cancelRequested()
            }
        }

        // Real progress bar driven strictly by model progress (no fake animation)
        Rectangle {
            Layout.fillWidth: true
            height: 6
            radius: 3
            color: ZepicaTheme.bgInput
            clip: true

            Rectangle {
                objectName: "zepicaTaskProgressFill"
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: Math.round(parent.width * (root.clampedProgress / 100.0))
                radius: 3
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: ZepicaTheme.accentCobalt }
                    GradientStop { position: 1.0; color: ZepicaTheme.accentPrimary }
                }
            }
        }
    }
}
