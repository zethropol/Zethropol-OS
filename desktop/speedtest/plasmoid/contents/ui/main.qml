import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Plasma5Support

PlasmoidItem {
    id: root

    Plasmoid.title: "Zethropol Hız Testi"
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground

    readonly property bool isPanelFormFactor: Plasmoid.formFactor === PlasmaCore.Types.Horizontal
        || Plasmoid.formFactor === PlasmaCore.Types.Vertical
    preferredRepresentation: root.isPanelFormFactor ? compactRepresentation : fullRepresentation

    readonly property int cardOpacity: Plasmoid.configuration.cardOpacity !== undefined
        ? Plasmoid.configuration.cardOpacity : 92
    readonly property real effectiveOpacity: Math.max(0.45, Math.min(1.0, cardOpacity / 100.0))

    readonly property color themeBgBase: Kirigami.Theme.backgroundColor
    readonly property color themeBgSurface: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeTextMain: Kirigami.Theme.textColor
    readonly property color themeTextMuted: Kirigami.Theme.disabledTextColor
    readonly property color themeHighlightText: Kirigami.Theme.highlightedTextColor

    property bool hasLastResult: false
    property double lastDownloadMbps: 0.0
    property double lastUploadMbps: 0.0
    property double lastPingMs: 0.0
    property string lastTimestamp: ""
    property string lastServerName: ""
    property bool networkOnline: true
    property string connectionType: ""
    property bool launchCooldown: false

    readonly property string queryCmd: "zethropol-speedtest --last-json"

    function refreshSummary() {
        summarySource.connectSource(root.queryCmd)
    }

    function launchSpeedtestApp() {
        if (root.launchCooldown) {
            return
        }
        root.launchCooldown = true
        cooldownTimer.restart()
        launcher.connectSource("zethropol-speedtest")
    }

    Timer {
        id: cooldownTimer
        interval: 1500
        onTriggered: root.launchCooldown = false
    }

    Timer {
        id: refreshTimer
        interval: 60000
        running: root.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: root.refreshSummary()
    }

    Plasma5Support.DataSource {
        id: launcher
        engine: "executable"
        connectedSources: []
        onNewData: function(sourceName) { disconnectSource(sourceName) }
    }

    Plasma5Support.DataSource {
        id: summarySource
        engine: "executable"
        connectedSources: []
        onNewData: function(sourceName, data) {
            disconnectSource(sourceName)
            const out = (data["stdout"] || "").trim()
            if (out.length === 0) {
                return
            }
            try {
                const parsed = JSON.parse(out)
                root.networkOnline = parsed.online !== undefined ? Boolean(parsed.online) : true
                root.connectionType = parsed.connectionType || ""
                root.hasLastResult = Boolean(parsed.hasLast)
                if (root.hasLastResult) {
                    root.lastDownloadMbps = Number(parsed.downloadMbps || 0)
                    root.lastUploadMbps = Number(parsed.uploadMbps || 0)
                    root.lastPingMs = Number(parsed.pingMs || 0)
                    root.lastTimestamp = parsed.timestamp || ""
                    root.lastServerName = parsed.serverName || ""
                }
            } catch (e) {
                // Ignore malformed output gracefully
            }
        }
    }

    compactRepresentation: Item {
        id: compactRoot
        implicitWidth: compactPill.implicitWidth + 8
        implicitHeight: Math.max(30, compactPill.implicitHeight + 4)

        Rectangle {
            id: compactPill
            anchors.centerIn: parent
            implicitWidth: compactRow.implicitWidth + 16
            implicitHeight: 30
            radius: 9
            border.width: 1
            border.color: compactMouse.containsMouse
                ? root.themeAccent
                : Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.55)

            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop {
                    position: 0.0
                    color: compactMouse.containsMouse
                        ? Qt.lighter(root.themeBgSurface, 1.15)
                        : root.themeBgSurface
                }
                GradientStop { position: 1.0; color: root.themeBgBase }
            }

            RowLayout {
                id: compactRow
                anchors.centerIn: parent
                spacing: 6

                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    color: root.networkOnline ? "#10B981" : "#EF4444"
                }

                Text {
                    text: root.hasLastResult
                        ? ("↓ " + root.lastDownloadMbps.toFixed(0) + " Mbps")
                        : "Hız Testi"
                    textFormat: Text.PlainText
                    color: root.themeTextMain
                    font.pixelSize: 12
                    font.bold: true
                }
            }

            MouseArea {
                id: compactMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.expanded = !root.expanded
            }

            Controls.ToolTip.visible: compactMouse.containsMouse
            Controls.ToolTip.delay: 400
            Controls.ToolTip.text: root.hasLastResult
                ? ("İndirme: " + root.lastDownloadMbps.toFixed(1) + " Mbps • Yükleme: "
                   + root.lastUploadMbps.toFixed(1) + " Mbps • Ping: "
                   + root.lastPingMs.toFixed(0) + " ms")
                : "Zethropol Hız Testi — Tıklayarak açın"
        }
    }

    fullRepresentation: Item {
        id: fullRoot
        implicitWidth: 292
        implicitHeight: Math.max(146, contentCol.implicitHeight + 36)
        Layout.minimumWidth: 256
        Layout.minimumHeight: Math.max(136, contentCol.implicitHeight + 36)
        Layout.preferredWidth: 292
        Layout.preferredHeight: implicitHeight

        Rectangle {
            id: cardBg
            anchors.fill: parent
            anchors.margins: 6
            radius: 14
            color: Qt.rgba(root.themeBgBase.r, root.themeBgBase.g, root.themeBgBase.b, root.effectiveOpacity)
            border.width: 1
            border.color: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.45)
            clip: true

            ColumnLayout {
                id: contentCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 12
                spacing: 8

            // Header row
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    color: root.networkOnline ? "#10B981" : "#EF4444"
                }

                Text {
                    text: "ZETHROPOL HIZ TESTİ"
                    textFormat: Text.PlainText
                    color: root.themeAccent
                    font.pixelSize: 10
                    font.bold: true
                    font.letterSpacing: 1.1
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }

                Text {
                    visible: root.connectionType.length > 0
                    text: root.connectionType
                    textFormat: Text.PlainText
                    color: root.themeTextMuted
                    font.pixelSize: 9
                }

                Rectangle {
                    width: 22
                    height: 22
                    radius: 6
                    color: refreshMouse.containsMouse
                        ? Qt.lighter(root.themeBgSurface, 1.15)
                        : root.themeBgSurface
                    border.width: 1
                    border.color: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.35)

                    Text {
                        anchors.centerIn: parent
                        text: "↻"
                        textFormat: Text.PlainText
                        color: root.themeTextMain
                        font.pixelSize: 11
                    }

                    MouseArea {
                        id: refreshMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.refreshSummary()
                    }
                }
            }

            // Last measurement summary (when available)
            Rectangle {
                visible: root.hasLastResult
                Layout.fillWidth: true
                implicitHeight: metricsCol.implicitHeight + 10
                radius: 9
                color: root.themeBgSurface
                border.width: 1
                border.color: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.30)

                ColumnLayout {
                    id: metricsCol
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 3

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text { text: "İndirme"; textFormat: Text.PlainText; color: root.themeTextMuted; font.pixelSize: 9 }
                            Text {
                                text: root.lastDownloadMbps.toFixed(1) + " Mbps"
                                textFormat: Text.PlainText
                                color: "#10B981"
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text { text: "Yükleme"; textFormat: Text.PlainText; color: root.themeTextMuted; font.pixelSize: 9 }
                            Text {
                                text: root.lastUploadMbps.toFixed(1) + " Mbps"
                                textFormat: Text.PlainText
                                color: root.themeAccent
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text { text: "Ping"; textFormat: Text.PlainText; color: root.themeTextMuted; font.pixelSize: 9 }
                            Text {
                                text: root.lastPingMs.toFixed(0) + " ms"
                                textFormat: Text.PlainText
                                color: "#F59E0B"
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: root.lastTimestamp.length > 0
                        text: root.lastTimestamp + (root.lastServerName.length > 0 ? (" • " + root.lastServerName) : "")
                        textFormat: Text.PlainText
                        color: root.themeTextMuted
                        font.pixelSize: 9
                        elide: Text.ElideRight
                    }
                }
            }

            // Fallback description when no previous measurement exists
            Text {
                visible: !root.hasLastResult
                Layout.fillWidth: true
                text: "İndirme, yükleme ve gecikme ölçümünü tek tıkla başlatın."
                textFormat: Text.PlainText
                color: root.themeTextMuted
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }

            // Styled primary launch button
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 32
                radius: 8
                opacity: root.launchCooldown ? 0.65 : 1.0
                gradient: Gradient {
                    orientation: Gradient.Vertical
                    GradientStop {
                        position: 0.0
                        color: launchMouse.containsMouse
                            ? Qt.lighter(root.themeAccent, 1.12)
                            : root.themeAccent
                    }
                    GradientStop {
                        position: 1.0
                        color: Qt.darker(root.themeAccent, 1.15)
                    }
                }

                Text {
                    anchors.centerIn: parent
                    text: root.launchCooldown ? "Başlatılıyor..." : "Hız Testini Başlat"
                    textFormat: Text.PlainText
                    color: root.themeHighlightText
                    font.pixelSize: 11
                    font.bold: true
                }

                MouseArea {
                    id: launchMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: root.launchCooldown ? Qt.ArrowCursor : Qt.PointingHandCursor
                    onClicked: root.launchSpeedtestApp()
                }
            }
        }
        }

        MultiEffect {
            source: cardBg
            anchors.fill: cardBg
            z: -1
            shadowEnabled: true
            shadowBlur: 0.45
            shadowVerticalOffset: 2
            shadowColor: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.26)
        }
    }
}
