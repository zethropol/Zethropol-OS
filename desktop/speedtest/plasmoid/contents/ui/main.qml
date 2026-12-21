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

    Plasma5Support.DataSource {
        id: launcher
        engine: "executable"
        connectedSources: []
        onNewData: function(sourceName) { disconnectSource(sourceName) }
    }

    fullRepresentation: Rectangle {
        implicitWidth: 260
        implicitHeight: 130
        Layout.minimumWidth: 220
        Layout.minimumHeight: 110
        radius: 14
        color: Qt.rgba(5 / 255, 10 / 255, 24 / 255, root.effectiveOpacity)
        border.width: 1
        border.color: Qt.rgba(42 / 255, 68 / 255, 138 / 255, Math.max(0.35, root.effectiveOpacity))
        clip: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            Controls.Label {
                text: "ZETHROPOL HIZ TESTİ"
                color: "#00E5FF"
                font.pixelSize: 10
                font.bold: true
                font.letterSpacing: 1.1
            }

            Controls.Label {
                Layout.fillWidth: true
                text: "İndirme, yükleme ve gecikme ölçümünü tek tıkla başlatın."
                color: "#C4D4EC"
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }

            Controls.Button {
                text: "Hız Testini Başlat"
                Layout.fillWidth: true
                onClicked: launcher.connectSource("zethropol-speedtest")
            }
        }
    }
}
