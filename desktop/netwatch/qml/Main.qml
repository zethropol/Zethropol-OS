import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 980
    height: 680
    minimumWidth: 760
    minimumHeight: 520
    visible: true
    title: "Zethropol NetWatch — Canlı Ağ İzleme & Güvenlik"
    color: "#0B1020"

    property int activeTab: 0

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Header & Network Profile Bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 96
            radius: 12
            color: "#131B2E"
            border.color: NetWatch.autoStrictRecommended ? "#F59E0B" : "#1E293B"
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 16

                Image {
                    source: "qrc:/icons/zethropol-netwatch.png"
                    Layout.preferredWidth: 46
                    Layout.preferredHeight: 46
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    RowLayout {
                        spacing: 10
                        Text {
                            text: "Zethropol NetWatch"
                            color: "#F8FAFC"
                            font.pixelSize: 20
                            font.bold: true
                        }
                        Rectangle {
                            radius: 6
                            color: NetWatch.serviceAvailable ? "#064E3B" : "#7F1D1D"
                            implicitWidth: statusLabel.implicitWidth + 14
                            implicitHeight: 22
                            Text {
                                id: statusLabel
                                anchors.centerIn: parent
                                text: NetWatch.serviceAvailable ? "SERVİS AKTİF" : "ÇEVRİMDIŞI"
                                color: NetWatch.serviceAvailable ? "#6EE7B7" : "#FCA5A5"
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }
                    }

                    Text {
                        text: NetWatch.policySummary
                        color: NetWatch.autoStrictRecommended ? "#FCD34D" : "#94A3B8"
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                RowLayout {
                    spacing: 8
                    Repeater {
                        model: [
                            { id: "standard", label: "Standard" },
                            { id: "strict", label: "Strict" },
                            { id: "offline_ai", label: "Offline-AI" }
                        ]
                        delegate: Button {
                            text: modelData.label
                            onClicked: NetWatch.setNetworkProfile(modelData.id)
                            background: Rectangle {
                                radius: 8
                                color: NetWatch.activeProfile === modelData.id ? "#0284C7" : "#1E293B"
                                border.color: NetWatch.activeProfile === modelData.id ? "#38BDF8" : "#334155"
                            }
                            contentItem: Text {
                                text: parent.text
                                color: "#F8FAFC"
                                font.pixelSize: 12
                                font.bold: NetWatch.activeProfile === modelData.id
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }
            }
        }

        // Summary Metric Cards
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Repeater {
                model: [
                    { title: "Aktif Bağlantı", value: NetWatch.totalConnectionCount.toString(), accent: "#38BDF8" },
                    { title: "Bilinmeyen / Uyarı", value: NetWatch.unknownConnectionCount.toString(), accent: NetWatch.unknownConnectionCount > 0 ? "#EF4444" : "#10B981" },
                    { title: "Toplam İndirme (RX)", value: NetWatch.totalRxFormatted, accent: "#A78BFA" },
                    { title: "Toplam Gönderme (TX)", value: NetWatch.totalTxFormatted, accent: "#F59E0B" }
                ]
                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 68
                    radius: 10
                    color: "#131B2E"
                    border.color: "#1E293B"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 2
                        Text {
                            text: modelData.title
                            color: "#94A3B8"
                            font.pixelSize: 11
                        }
                        Text {
                            text: modelData.value
                            color: modelData.accent
                            font.pixelSize: 20
                            font.bold: true
                        }
                    }
                }
            }
        }

        // Filter & Tab Controls
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Button {
                text: "Canlı Bağlantılar"
                onClicked: root.activeTab = 0
                background: Rectangle {
                    radius: 8
                    color: root.activeTab === 0 ? "#1D4ED8" : "#131B2E"
                    border.color: "#334155"
                }
                contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }

            Button {
                text: "Uygulamalar (" + NetWatch.apps.length + ")"
                onClicked: root.activeTab = 1
                background: Rectangle {
                    radius: 8
                    color: root.activeTab === 1 ? "#1D4ED8" : "#131B2E"
                    border.color: "#334155"
                }
                contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }

            CheckBox {
                text: "Yalnızca Bilinmeyenler"
                checked: NetWatch.onlyUnknown
                onToggled: NetWatch.onlyUnknown = checked
                contentItem: Text {
                    text: parent.text
                    color: "#E2E8F0"
                    font.pixelSize: 12
                    leftPadding: parent.indicator.width + 6
                    verticalAlignment: Text.AlignVCenter
                }
            }

            TextField {
                Layout.fillWidth: true
                placeholderText: "Uygulama veya hedef IP ara..."
                text: NetWatch.searchQuery
                onTextChanged: NetWatch.searchQuery = text
                color: "#F8FAFC"
                placeholderTextColor: "#64748B"
                background: Rectangle {
                    radius: 8
                    color: "#131B2E"
                    border.color: "#334155"
                }
            }

            Button {
                text: "Yenile"
                onClicked: NetWatch.refresh()
                background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                contentItem: Text { text: parent.text; color: "#38BDF8"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
        }

        // List Area
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 12
            color: "#131B2E"
            border.color: "#1E293B"
            clip: true

            ListView {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8
                visible: root.activeTab === 0
                model: NetWatch.connections

                delegate: Rectangle {
                    width: ListView.view.width
                    height: modelData.isUnknown ? 66 : 48
                    radius: 8
                    color: modelData.isUnknown ? "#2A1520" : "#0F172A"
                    border.color: modelData.isUnknown ? "#EF4444" : "#1E293B"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 3

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            Text {
                                text: modelData.processName + (modelData.pid > 0 ? " (PID " + modelData.pid + ")" : "")
                                color: "#F8FAFC"
                                font.bold: true
                                font.pixelSize: 13
                                Layout.preferredWidth: 210
                                elide: Text.ElideRight
                            }
                            Text {
                                text: modelData.protocol + " · " + modelData.state
                                color: "#38BDF8"
                                font.pixelSize: 12
                                Layout.preferredWidth: 110
                            }
                            Text {
                                text: modelData.remoteAddr
                                color: "#CBD5E1"
                                font.pixelSize: 12
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Text {
                                text: modelData.isUnknown ? "BİLİNMEYEN" : (modelData.isLocalOnly ? "YEREL" : "TANINAN")
                                color: modelData.isUnknown ? "#FCA5A5" : (modelData.isLocalOnly ? "#94A3B8" : "#6EE7B7")
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }

                        Text {
                            visible: modelData.isUnknown && modelData.riskReason.length > 0
                            text: "Uyarı: " + modelData.riskReason
                            color: "#FCA5A5"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            ListView {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8
                visible: root.activeTab === 1
                model: NetWatch.apps

                delegate: Rectangle {
                    width: ListView.view.width
                    height: 64
                    radius: 8
                    color: modelData.blocked ? "#2E1025" : (modelData.unknownCount > 0 ? "#2A1520" : "#0F172A")
                    border.color: modelData.blocked ? "#F43F5E" : (modelData.unknownCount > 0 ? "#EF4444" : "#1E293B")

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 14

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            RowLayout {
                                spacing: 8
                                Text {
                                    text: modelData.processName
                                    color: "#F8FAFC"
                                    font.bold: true
                                    font.pixelSize: 13
                                }
                                Text {
                                    visible: modelData.cgroupPath.length > 0
                                    text: "[cgroup v2]"
                                    color: "#38BDF8"
                                    font.pixelSize: 10
                                }
                            }
                            Text {
                                text: modelData.binaryPath.length > 0 ? modelData.binaryPath : "Yol doğrulanamadı"
                                color: "#64748B"
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        Text {
                            text: "Bağ: " + modelData.connectionCount + " · Dış: " + modelData.externalCount + " · RX " + modelData.rxFormatted + " / TX " + modelData.txFormatted
                            color: "#CBD5E1"
                            font.pixelSize: 11
                        }

                        Text {
                            text: modelData.blocked ? "ENGELLİ" : (modelData.unknownCount > 0 ? ("Uyarı: " + modelData.unknownCount) : "Temiz")
                            color: modelData.blocked ? "#FDA4AF" : (modelData.unknownCount > 0 ? "#FCA5A5" : "#6EE7B7")
                            font.pixelSize: 11
                            font.bold: true
                        }

                        Button {
                            text: modelData.blocked ? "İzin Ver" : "Engelle"
                            onClicked: NetWatch.setAppNetworkRule(
                                           modelData.processName,
                                           modelData.blocked ? "allow" : "block",
                                           modelData.cgroupPath)
                            background: Rectangle {
                                radius: 6
                                color: modelData.blocked ? "#065F46" : "#7F1D1D"
                                border.color: modelData.blocked ? "#10B981" : "#EF4444"
                            }
                            contentItem: Text {
                                text: parent.text
                                color: "#F8FAFC"
                                font.pixelSize: 11
                                font.bold: true
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }
            }
        }

        // Footer Status
        Text {
            visible: NetWatch.statusMessage.length > 0
            text: NetWatch.statusMessage
            color: "#38BDF8"
            font.pixelSize: 12
        }
    }
}
