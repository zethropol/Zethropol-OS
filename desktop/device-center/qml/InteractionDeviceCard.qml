import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: card
    objectName: "interactionDeviceCard"

    required property string deviceId
    required property string displayName
    required property string deviceType
    required property bool isOnline
    required property bool isSelected
    required property bool isPrimary
    required property bool workspaceActive
    required property bool quick3dAvailable

    // Strict Single-Active-View3D GPU rule:
    // ONLY the single primary device card in an active, visible, non-minimized workspace may enable 3D.
    readonly property bool allow3D: workspaceActive && isPrimary && quick3dAvailable

    signal toggleSelectRequested(string deviceId)
    signal focusPrimaryRequested(string deviceId)

    implicitWidth: 230
    implicitHeight: 252
    radius: 14
    color: isPrimary ? "#111D3E" : (isSelected ? "#0E1A3D" : "#0B132B")
    opacity: isOnline ? 1.0 : 0.82
    border.width: isPrimary ? 2 : (isSelected ? 2 : 1)
    border.color: isPrimary
                  ? "#00E5FF"
                  : (isSelected ? "#2979FF" : (isOnline ? "#2A448A" : "#3B2F5E"))

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        // Top badges: Primary + Selection + Online/Offline
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Rectangle {
                visible: card.isPrimary
                color: "#00E5FF"
                radius: 6
                implicitWidth: primaryLbl.implicitWidth + 10
                implicitHeight: 18
                Label {
                    id: primaryLbl
                    anchors.centerIn: parent
                    text: "Birincil"
                    color: "#050818"
                    font.pixelSize: 10
                    font.bold: true
                }
            }

            Rectangle {
                color: card.isOnline ? "#0F3D2E" : "#2D1E47"
                border.color: card.isOnline ? "#22C55E" : "#8B5CF6"
                border.width: 1
                radius: 6
                implicitWidth: statusLbl.implicitWidth + 10
                implicitHeight: 18
                Label {
                    id: statusLbl
                    anchors.centerIn: parent
                    text: card.isOnline ? "Çevrimiçi" : "Çevrimdışı"
                    color: card.isOnline ? "#86EFAC" : "#DDD6FE"
                    font.pixelSize: 10
                    font.bold: true
                }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                width: 18
                height: 18
                radius: 5
                color: card.isSelected ? "#00E5FF" : "transparent"
                border.width: 1.5
                border.color: card.isSelected ? "#00E5FF" : "#64748B"

                Label {
                    anchors.centerIn: parent
                    visible: card.isSelected
                    text: "✓"
                    color: "#050818"
                    font.pixelSize: 11
                    font.bold: true
                }
            }
        }

        // Visual preview: Device3DViewport is ONLY active on the single primary card.
        Device3DViewport {
            id: viewport
            objectName: "interactionCardViewport"
            Layout.fillWidth: true
            Layout.preferredHeight: 128
            deviceType: card.deviceType
            isOnline: card.isOnline
            active: card.allow3D
            quick3dEnabled: card.allow3D
        }

        // Device name & type
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: card.displayName
                color: "#EAF2FF"
                font.pixelSize: 13
                font.bold: true
                elide: Text.ElideRight
            }

            Label {
                Layout.fillWidth: true
                text: card.deviceType + (card.isOnline ? "" : " • İşlem dışı")
                color: "#94A3B8"
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }

        // Selection & focus actions (never grants operation permission by itself)
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            ZethropolButton {
                Layout.fillWidth: true
                implicitHeight: 28
                tone: card.isSelected ? "primary" : "secondary"
                text: card.isSelected ? "Seçimi Kaldır" : "Seç"
                onClicked: card.toggleSelectRequested(card.deviceId)
            }

            ZethropolButton {
                visible: !card.isPrimary
                implicitHeight: 28
                tone: "secondary"
                text: "Odakla"
                onClicked: card.focusPrimaryRequested(card.deviceId)
            }
        }
    }
}
