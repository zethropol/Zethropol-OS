import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Plasma5Support

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

    readonly property int cardOpacity: Plasmoid.configuration.cardOpacity !== undefined
        ? Plasmoid.configuration.cardOpacity : 92
    readonly property real effectiveOpacity: Math.max(0.15, Math.min(1.0, cardOpacity / 100.0))

    property int activeTab: 0 // 0 = Brifing, 1 = Özet (Digest)
    property string todayText: Qt.formatDate(new Date(), "dd.MM.yyyy")
    property var briefingItems: [{"tag": "DURUM", "text": "Brifing yükleniyor..."}]
    property var digestItems: []

    Plasma5Support.DataSource {
        id: execSource
        engine: "executable"
        connectedSources: []
        onNewData: function(sourceName, data) {
            var stdout = data["stdout"] || ""
            if (stdout.trim().length > 0) {
                try {
                    var parsed = JSON.parse(stdout)
                    if (parsed.date) root.todayText = parsed.date
                    if (parsed.briefing) root.briefingItems = parsed.briefing
                    if (parsed.digest) root.digestItems = parsed.digest
                } catch (e) {}
            }
            disconnectSource(sourceName)
        }
    }

    function refresh(clearDigest) {
        var cmd = clearDigest ? "/usr/bin/zethropol-briefing-snapshot --clear-digest" : "/usr/bin/zethropol-briefing-snapshot"
        execSource.connectSource(cmd)
    }

    Timer {
        interval: 15 * 60 * 1000
        running: true
        repeat: true
        onTriggered: root.refresh(false)
    }

    Component.onCompleted: root.refresh(false)

    fullRepresentation: Rectangle {
        implicitWidth: 360
        implicitHeight: 280
        Layout.minimumWidth: 280
        Layout.minimumHeight: 210
        radius: 14
        color: Qt.rgba(11 / 255, 19 / 255, 43 / 255, root.effectiveOpacity)
        border.width: 1
        border.color: Qt.rgba(37 / 255, 54 / 255, 83 / 255, Math.max(0.45, root.effectiveOpacity))
        clip: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Controls.Label {
                    text: "ZETHROPOL BRİFİNG"
                    color: "#00E5FF"
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.1
                    Layout.fillWidth: true
                }

                Controls.Label {
                    text: root.todayText
                    color: "#AEB8C5"
                    font.pixelSize: 10
                }

                Controls.ToolButton {
                    text: "↻"
                    onClicked: root.refresh(false)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.Button {
                    text: "Günlük Brifing"
                    Layout.fillWidth: true
                    highlighted: root.activeTab === 0
                    onClicked: root.activeTab = 0
                }

                Controls.Button {
                    text: "Özet (" + root.digestItems.length + ")"
                    Layout.fillWidth: true
                    highlighted: root.activeTab === 1
                    onClicked: root.activeTab = 1
                }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                model: root.activeTab === 0
                    ? root.briefingItems
                    : (root.digestItems.length > 0
                        ? root.digestItems
                        : [{"title": "ÖZET KUYRUĞU", "body": "Bekleyen bildirim özeti yok."}])

                delegate: Rectangle {
                    width: ListView.view.width
                    height: itemCol.implicitHeight + 12
                    radius: 8
                    color: "#111D3E"
                    border.width: 1
                    border.color: "#253653"

                    ColumnLayout {
                        id: itemCol
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 8 }
                        spacing: 2

                        Controls.Label {
                            text: root.activeTab === 0 ? (modelData.tag || "BİLGİ") : (modelData.title || "Bildirim")
                            color: "#00E5FF"
                            font.pixelSize: 10
                            font.bold: true
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: root.activeTab === 0 ? (modelData.text || "") : (modelData.body || "")
                            color: "#F5F8FC"
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            Controls.Button {
                visible: root.activeTab === 1 && root.digestItems.length > 0
                text: "Özet Kuyruğunu Temizle"
                Layout.fillWidth: true
                onClicked: root.refresh(true)
            }
        }
    }
}
