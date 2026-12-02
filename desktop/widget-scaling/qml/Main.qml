import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "widgetScalingMainWindow"

    visible: true
    width: 920
    height: 640
    minimumWidth: 680
    minimumHeight: 500
    title: "Zethropol Widget Scaling — 1366x768 Kompakt Yerleşim Yönetimi"
    color: "#050818"

    property var widgetCards: ScalingBridge.allWidgetMetrics()

    Connections {
        target: ScalingBridge
        function onStateChanged() {
            root.widgetCards = ScalingBridge.allWidgetMetrics()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: ScalingBridge.isCompact ? 12 : 16
        spacing: ScalingBridge.isCompact ? 10 : 14

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerRow.implicitHeight + 20
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            RowLayout {
                id: headerRow
                anchors.fill: parent
                anchors.margins: 10
                spacing: 12

                Rectangle {
                    width: 42
                    height: 42
                    radius: 10
                    color: "#050818"
                    border.width: 1
                    border.color: "#00E5FF"
                    clip: true

                    Image {
                        anchors.fill: parent
                        anchors.margins: 3
                        source: "qrc:/icons/zethropol-widget-scaling-256.png"
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        text: "Zethropol Merkezi Widget Ölçekleme Profili"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: ScalingBridge.headerFontSize + 2
                        font.bold: true
                    }

                    Text {
                        objectName: "widgetScalingStatusLabel"
                        text: ScalingBridge.statusBanner
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: ScalingBridge.bodyFontSize
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                Rectangle {
                    radius: 7
                    color: ScalingBridge.isCompact ? "#11334A" : "#1B1645"
                    border.width: 1
                    border.color: ScalingBridge.isCompact ? "#00E5FF" : "#7C4DFF"
                    implicitWidth: modeBadge.implicitWidth + 14
                    implicitHeight: modeBadge.implicitHeight + 6

                    Text {
                        id: modeBadge
                        objectName: "widgetScalingModeBadge"
                        anchors.centerIn: parent
                        text: ScalingBridge.isCompact ? "KOMPAKT (768p)" : "STANDART"
                        textFormat: Text.PlainText
                        color: ScalingBridge.isCompact ? "#00E5FF" : "#D6C4FF"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
            }
        }

        // Profile selector & resolution simulator
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: controlsCol.implicitHeight + 20
            radius: 12
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            ColumnLayout {
                id: controlsCol
                anchors.fill: parent
                anchors.margins: 10
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: "Ölçekleme Profili:"
                        textFormat: Text.PlainText
                        color: "#E6F1FF"
                        font.pixelSize: 13
                        font.bold: true
                    }

                    ZethropolButton {
                        objectName: "profileAutoButton"
                        text: "Otomatik (auto)"
                        checked: ScalingBridge.profile === "auto"
                        onClicked: ScalingBridge.setProfile("auto")
                    }

                    ZethropolButton {
                        objectName: "profileCompactButton"
                        text: "Kompakt 768p (compact)"
                        checked: ScalingBridge.profile === "compact"
                        onClicked: ScalingBridge.setProfile("compact")
                    }

                    ZethropolButton {
                        objectName: "profileStandardButton"
                        text: "Standart (standard)"
                        checked: ScalingBridge.profile === "standard"
                        onClicked: ScalingBridge.setProfile("standard")
                    }

                    Item { Layout.fillWidth: true }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: "Ekran Önizleme:"
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                    }

                    ZethropolButton {
                        objectName: "sim1366Button"
                        text: "Lenovo G50-80 (1366x768)"
                        onClicked: ScalingBridge.setSimulatedScreenSize(1366, 768)
                    }

                    ZethropolButton {
                        objectName: "sim1920Button"
                        text: "Full HD (1920x1080)"
                        onClicked: ScalingBridge.setSimulatedScreenSize(1920, 1080)
                    }

                    ZethropolButton {
                        objectName: "simResetButton"
                        text: "Gerçek Ekran"
                        onClicked: ScalingBridge.resetToPrimaryScreen()
                    }

                    Item { Layout.fillWidth: true }

                    Text {
                        objectName: "boundsSummaryLabel"
                        text: "Sınır: ≤ " + ScalingBridge.maxWidgetWidth + "x" + ScalingBridge.maxWidgetHeight + " px"
                        textFormat: Text.PlainText
                        color: "#00E5FF"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }
            }
        }

        // Scrollable widget metrics grid
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            GridLayout {
                width: root.width - (ScalingBridge.isCompact ? 32 : 40)
                columns: root.width < 740 ? 1 : 2
                columnSpacing: 12
                rowSpacing: 12

                Repeater {
                    model: root.widgetCards

                    Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: cardCol.implicitHeight + 22
                        radius: 12
                        color: "#0A1030"
                        border.width: 1
                        border.color: modelData.isCompact ? "#2979FF" : "#1F3370"

                        ColumnLayout {
                            id: cardCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: modelData.title
                                    textFormat: Text.PlainText
                                    color: "#FFFFFF"
                                    font.pixelSize: ScalingBridge.headerFontSize
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: modelData.effectiveProfile.toUpperCase()
                                    textFormat: Text.PlainText
                                    color: "#00E5FF"
                                    font.pixelSize: 11
                                    font.bold: true
                                }
                            }

                            Text {
                                text: "Tercih Edilen: " + modelData.preferredWidth + " x " + modelData.preferredHeight + " px"
                                textFormat: Text.PlainText
                                color: "#E6F1FF"
                                font.pixelSize: ScalingBridge.bodyFontSize
                            }

                            Text {
                                text: "Minimum: " + modelData.minWidth + " x " + modelData.minHeight + " px  •  Maksimum: "
                                      + modelData.maxWidth + " x " + modelData.maxHeight + " px"
                                textFormat: Text.PlainText
                                color: "#B8D8FF"
                                font.pixelSize: ScalingBridge.bodyFontSize
                            }

                            Text {
                                text: "İç Boşluk: " + modelData.cardPadding + "px  •  Aralık: " + modelData.itemSpacing
                                      + "px  •  Yazı: " + modelData.headerFontSize + "/" + modelData.bodyFontSize + "px"
                                textFormat: Text.PlainText
                                color: "#9BB8E8"
                                font.pixelSize: ScalingBridge.bodyFontSize
                            }
                        }
                    }
                }
            }
        }
    }
}
