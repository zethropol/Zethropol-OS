import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "widgetScalingMainWindow"

    visible: true
    width: 860
    height: 600
    minimumWidth: 420
    minimumHeight: 340
    title: "Zethropol Widget Scaling — Dinamik Konteyner Ölçekleme"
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
        anchors.margins: ScalingBridge.cardPadding
        spacing: ScalingBridge.itemSpacing

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerRow.implicitHeight + ScalingBridge.cardPadding * 2
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            RowLayout {
                id: headerRow
                anchors.fill: parent
                anchors.margins: ScalingBridge.cardPadding
                spacing: ScalingBridge.itemSpacing

                Rectangle {
                    width: ScalingBridge.iconSize + 6
                    height: ScalingBridge.iconSize + 6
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
                        text: "Zethropol Dinamik Widget Ölçekleme"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: ScalingBridge.headerFontSize + 1
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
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
                    color: "#11334A"
                    border.width: 1
                    border.color: "#00E5FF"
                    implicitWidth: scaleBadge.implicitWidth + 14
                    implicitHeight: scaleBadge.implicitHeight + 6

                    Text {
                        id: scaleBadge
                        objectName: "widgetScalingFactorBadge"
                        anchors.centerIn: parent
                        text: ScalingBridge.effectiveScale.toFixed(2) + "x"
                        textFormat: Text.PlainText
                        color: "#00E5FF"
                        font.pixelSize: ScalingBridge.bodyFontSize
                        font.bold: true
                    }
                }
            }
        }

        // Dynamic scaling controls
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: controlsCol.implicitHeight + ScalingBridge.cardPadding * 2
            radius: 12
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            ColumnLayout {
                id: controlsCol
                anchors.fill: parent
                anchors.margins: ScalingBridge.cardPadding
                spacing: ScalingBridge.itemSpacing

                Flow {
                    Layout.fillWidth: true
                    spacing: ScalingBridge.itemSpacing

                    ZethropolButton {
                        objectName: "toggleAutoFitButton"
                        text: ScalingBridge.autoFit ? "Otomatik Boyut Uyumu: Açık" : "Otomatik Boyut Uyumu: Kapalı"
                        checked: ScalingBridge.autoFit
                        onClicked: ScalingBridge.setAutoFit(!ScalingBridge.autoFit)
                    }

                    ZethropolButton {
                        objectName: "scale080Button"
                        text: "0.80x"
                        checked: Math.abs(ScalingBridge.userScaleMultiplier - 0.80) < 0.01
                        onClicked: ScalingBridge.setUserScaleMultiplier(0.80)
                    }

                    ZethropolButton {
                        objectName: "scale100Button"
                        text: "1.00x"
                        checked: Math.abs(ScalingBridge.userScaleMultiplier - 1.00) < 0.01
                        onClicked: ScalingBridge.setUserScaleMultiplier(1.00)
                    }

                    ZethropolButton {
                        objectName: "scale120Button"
                        text: "1.20x"
                        checked: Math.abs(ScalingBridge.userScaleMultiplier - 1.20) < 0.01
                        onClicked: ScalingBridge.setUserScaleMultiplier(1.20)
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: ScalingBridge.itemSpacing

                    ZethropolButton {
                        objectName: "boxSmallButton"
                        text: "Küçük Kutu (300x240)"
                        onClicked: ScalingBridge.setContainerSize(300, 240)
                    }

                    ZethropolButton {
                        objectName: "boxMediumButton"
                        text: "Orta Kutu (520x400)"
                        onClicked: ScalingBridge.setContainerSize(520, 400)
                    }

                    ZethropolButton {
                        objectName: "boxLargeButton"
                        text: "Büyük Kutu (780x580)"
                        onClicked: ScalingBridge.setContainerSize(780, 580)
                    }
                }
            }
        }

        // Scrollable fluid widget cards
        Flickable {
            id: cardsFlick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: cardsGrid.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            GridLayout {
                id: cardsGrid
                width: cardsFlick.width
                columns: root.width < 560 ? 1 : 2
                columnSpacing: ScalingBridge.itemSpacing
                rowSpacing: ScalingBridge.itemSpacing

                Repeater {
                    model: root.widgetCards

                    Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: cardCol.implicitHeight + modelData.cardPadding * 2
                        radius: 12
                        color: "#0A1030"
                        border.width: 1
                        border.color: modelData.needsScroll ? "#7C4DFF" : "#2979FF"

                        ColumnLayout {
                            id: cardCol
                            anchors.fill: parent
                            anchors.margins: modelData.cardPadding
                            spacing: Math.max(4, modelData.itemSpacing - 2)

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: modelData.title
                                    textFormat: Text.PlainText
                                    color: "#FFFFFF"
                                    font.pixelSize: modelData.headerFontSize
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: modelData.effectiveScale.toFixed(2) + "x"
                                    textFormat: Text.PlainText
                                    color: "#00E5FF"
                                    font.pixelSize: modelData.bodyFontSize
                                    font.bold: true
                                }
                            }

                            Text {
                                text: "Konteyner: " + modelData.availableWidth + "x" + modelData.availableHeight
                                      + "  •  İç Alan: " + modelData.contentWidth + "x" + modelData.contentHeight
                                textFormat: Text.PlainText
                                color: "#E6F1FF"
                                font.pixelSize: modelData.bodyFontSize
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            Text {
                                text: "Boşluk: " + modelData.cardPadding + "px / " + modelData.itemSpacing
                                      + "px  •  Yazı: " + modelData.headerFontSize + "/" + modelData.bodyFontSize
                                      + "px  •  İkon: " + modelData.iconSize + "px  •  Sütun: " + modelData.layoutColumns
                                textFormat: Text.PlainText
                                color: "#B8D8FF"
                                font.pixelSize: modelData.bodyFontSize
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }
                }
            }
        }
    }
}
