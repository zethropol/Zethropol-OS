import QtQuick
import QtQuick.Effects
import QtQuick.Layouts

Rectangle {
    id: root
    property string title: ""
    property string badgeText: ""
    default property alias content: bodyContainer.data

    color: MarketTheme.panel
    radius: 10
    border.width: 1
    border.color: MarketTheme.panelBorder
    clip: true
    implicitHeight: panelLayout.implicitHeight + 24
    layer.enabled: true
    layer.effect: MultiEffect {
        shadowEnabled: true
        shadowBlur: 0.72
        shadowVerticalOffset: 4
        shadowColor: MarketTheme.neonShadow
    }

    ColumnLayout {
        id: panelLayout
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: root.title
                color: MarketTheme.textPrimary
                font.pixelSize: 13
                font.bold: true
                Layout.fillWidth: true
            }
            Rectangle {
                visible: root.badgeText.length > 0
                color: MarketTheme.bgSecondary
                border.color: MarketTheme.cyan
                border.width: 1
                radius: 4
                implicitWidth: badgeLbl.implicitWidth + 12
                implicitHeight: 20
                Text {
                    id: badgeLbl
                    anchors.centerIn: parent
                    text: root.badgeText
                    color: MarketTheme.cyan
                    font.pixelSize: 10
                    font.bold: true
                }
            }
        }

        ColumnLayout {
            id: bodyContainer
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 6
        }
    }
}
