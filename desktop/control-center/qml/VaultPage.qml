import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    clip: true
    contentWidth: availableWidth

    ColumnLayout {
        width: root.availableWidth - 32
        x: 16
        y: 16
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 4
                Label {
                    text: "ZCI Vault"
                    color: "#FFFFFF"
                    font.pixelSize: 22
                    font.bold: true
                }
                Label {
                    text: "LUKS2 + Btrfs şifreli AI depolama, Core bütünlüğü ve kurtarma yönetimi (D-Bus + Polkit)"
                    color: "#94A3B8"
                    font.pixelSize: 12
                }
            }
            Item { Layout.fillWidth: true }
            Button {
                text: "Yenile"
                onClicked: VaultBridge.refresh()
            }
        }

        // Status summary cards
        GridLayout {
            Layout.fillWidth: true
            columns: 4
            columnSpacing: 12
            rowSpacing: 12

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 82
                radius: 10
                color: "#0A1030"
                border.color: VaultBridge.vaultState === "unlocked" ? "#22C55E" : "#1F3370"
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    Label { text: "Vault Durumu"; color: "#94A3B8"; font.pixelSize: 11 }
                    Label {
                        text: VaultBridge.vaultState.toUpperCase()
                        color: VaultBridge.vaultState === "unlocked" ? "#4ADE80" : "#38BDF8"
                        font.pixelSize: 16
                        font.bold: true
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 82
                radius: 10
                color: "#0A1030"
                border.color: "#1F3370"
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    Label { text: "Depolama"; color: "#94A3B8"; font.pixelSize: 11 }
                    Label {
                        text: "LUKS2 · Btrfs (" + VaultBridge.sizeGib + " GiB)"
                        color: "#FFFFFF"
                        font.pixelSize: 14
                        font.bold: true
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 82
                radius: 10
                color: "#0A1030"
                border.color: "#1F3370"
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    Label { text: "Aktif ZCI Core"; color: "#94A3B8"; font.pixelSize: 11 }
                    Label {
                        text: VaultBridge.activeCoreVersion
                        color: "#FFFFFF"
                        font.pixelSize: 16
                        font.bold: true
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 82
                radius: 10
                color: "#0A1030"
                border.color: VaultBridge.recoveryReady ? "#22C55E" : "#F59E0B"
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    Label { text: "Kurtarma Hazırlığı"; color: "#94A3B8"; font.pixelSize: 11 }
                    Label {
                        text: VaultBridge.recoveryReady ? "Hazır (" + VaultBridge.externalBackups + " yedek)" : "Yedek / Anahtar Eksik"
                        color: VaultBridge.recoveryReady ? "#4ADE80" : "#FBBF24"
                        font.pixelSize: 14
                        font.bold: true
                    }
                }
            }
        }

        // Actions card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: actionsCol.implicitHeight + 24
            radius: 10
            color: "#0A1030"
            border.color: "#1F3370"

            ColumnLayout {
                id: actionsCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10

                Label {
                    text: "Vault Erişim ve Yaşam Döngüsü"
                    color: "#FFFFFF"
                    font.pixelSize: 14
                    font.bold: true
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    TextField {
                        id: passField
                        Layout.fillWidth: true
                        echoMode: TextInput.Password
                        placeholderText: "Vault parolası (Polkit ile doğrulanır)"
                    }
                    Button {
                        text: "Aç (Unlock)"
                        enabled: VaultBridge.serviceAvailable && passField.text.length > 0
                        onClicked: {
                            VaultBridge.unlock(passField.text)
                            passField.text = ""
                        }
                    }
                    Button {
                        text: "Kilitle (Lock)"
                        enabled: VaultBridge.serviceAvailable
                        onClicked: VaultBridge.lock()
                    }
                    Button {
                        text: "Snapshot Al"
                        enabled: VaultBridge.serviceAvailable
                        onClicked: VaultBridge.createSnapshot("manual-control-center")
                    }
                    Button {
                        text: "Core Geri Al"
                        enabled: VaultBridge.serviceAvailable
                        onClicked: VaultBridge.rollbackCore()
                    }
                }

                Label {
                    text: "Durum: " + VaultBridge.lastMessage + " · Aktif AI tutamağı: " + VaultBridge.activeClients
                    color: "#94A3B8"
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }

        // Subvolumes list
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: subCol.implicitHeight + 24
            radius: 10
            color: "#0A1030"
            border.color: "#1F3370"

            ColumnLayout {
                id: subCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 6

                Label {
                    text: "Btrfs Alt Hacimleri (" + VaultBridge.subvolumeCount + " / 7 bağlı)"
                    color: "#FFFFFF"
                    font.pixelSize: 14
                    font.bold: true
                }

                Repeater {
                    model: VaultBridge.subvolumes
                    delegate: RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: modelData.name || ""
                            color: "#38BDF8"
                            font.bold: true
                            Layout.preferredWidth: 150
                        }
                        Label {
                            text: modelData.responsibility || ""
                            color: "#CBD5E1"
                            Layout.fillWidth: true
                        }
                        Label {
                            text: modelData.present ? "Bağlı" : "Kilitli"
                            color: modelData.present ? "#4ADE80" : "#94A3B8"
                        }
                    }
                }
            }
        }

        Item { implicitHeight: 16 }
    }
}
