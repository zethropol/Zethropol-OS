import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "widgetScalingMainWindow"

    visible: true
    width: 880
    height: 620
    minimumWidth: 420
    minimumHeight: 360
    title: "Zethropol Widget Scaling — Dinamik Boyut ve Yazı Ölçekleme (%40 - %150)"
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
            radius: ScalingBridge.px(14, 3)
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
                    radius: ScalingBridge.px(10, 3)
                    color: "#050818"
                    border.width: 1
                    border.color: "#00E5FF"
                    clip: true

                    Image {
                        anchors.fill: parent
                        anchors.margins: ScalingBridge.px(3, 2)
                        source: "qrc:/icons/zethropol-widget-scaling-256.png"
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: ScalingBridge.px(2, 2)

                    Text {
                        text: "Zethropol Dinamik Widget ve Yazı Ölçekleme"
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
                    radius: ScalingBridge.px(7, 3)
                    color: "#11334A"
                    border.width: 1
                    border.color: "#00E5FF"
                    implicitWidth: scaleBadge.implicitWidth + ScalingBridge.px(14, 4)
                    implicitHeight: scaleBadge.implicitHeight + ScalingBridge.px(6, 4)

                    Text {
                        id: scaleBadge
                        objectName: "widgetScalingFactorBadge"
                        anchors.centerIn: parent
                        text: Math.round(ScalingBridge.effectiveScale * 100) + "% / Yazı " + Math.round(ScalingBridge.effectiveTextScale * 100) + "%"
                        textFormat: Text.PlainText
                        color: "#00E5FF"
                        font.pixelSize: ScalingBridge.bodyFontSize
                        font.bold: true
                    }
                }
            }
        }

        // Dynamic scaling & text scale controls
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: controlsCol.implicitHeight + ScalingBridge.cardPadding * 2
            radius: ScalingBridge.px(12, 3)
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            ColumnLayout {
                id: controlsCol
                anchors.fill: parent
                anchors.margins: ScalingBridge.cardPadding
                spacing: ScalingBridge.itemSpacing

                RowLayout {
                    Layout.fillWidth: true
                    spacing: ScalingBridge.px(10, 2)

                    Text {
                        text: "Genel ölçek çarpanı:"
                        textFormat: Text.PlainText
                        color: "#E6F1FF"
                        font.pixelSize: ScalingBridge.sp(12, 7)
                        font.bold: true
                        Layout.preferredWidth: ScalingBridge.px(145, 14)
                    }

                    Slider {
                        id: globalScaleSlider
                        objectName: "globalScaleSlider"
                        Layout.fillWidth: true
                        from: 40
                        to: 150
                        stepSize: 5
                        value: Math.round(ScalingBridge.userScaleMultiplier * 100)
                        onMoved: ScalingBridge.setUserScaleMultiplier(value / 100.0)
                    }

                    Text {
                        text: Math.round(ScalingBridge.userScaleMultiplier * 100) + "%"
                        textFormat: Text.PlainText
                        color: "#00E5FF"
                        font.pixelSize: ScalingBridge.sp(12, 7)
                        font.bold: true
                        Layout.preferredWidth: ScalingBridge.px(44, 14)
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: ScalingBridge.px(10, 2)

                    Text {
                        text: "Yazı/ölçek çarpanı:"
                        textFormat: Text.PlainText
                        color: "#E6F1FF"
                        font.pixelSize: ScalingBridge.sp(12, 7)
                        font.bold: true
                        Layout.preferredWidth: ScalingBridge.px(145, 14)
                    }

                    Slider {
                        id: textScaleSlider
                        objectName: "textScaleSlider"
                        Layout.fillWidth: true
                        from: 40
                        to: 150
                        stepSize: 5
                        value: Math.round(ScalingBridge.textScale * 100)
                        onMoved: ScalingBridge.setTextScale(value / 100.0)
                    }

                    Text {
                        text: Math.round(ScalingBridge.textScale * 100) + "%"
                        textFormat: Text.PlainText
                        color: "#7C4DFF"
                        font.pixelSize: ScalingBridge.sp(12, 7)
                        font.bold: true
                        Layout.preferredWidth: ScalingBridge.px(44, 14)
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: ScalingBridge.itemSpacing

                    ZethropolButton {
                        uiScale: ScalingBridge.effectiveScale
                        textScale: ScalingBridge.effectiveTextScale
                        objectName: "toggleAutoFitButton"
                        text: ScalingBridge.autoFit ? "Otomatik Boyut Uyumu: Açık" : "Otomatik Boyut Uyumu: Kapalı"
                        checked: ScalingBridge.autoFit
                        onClicked: ScalingBridge.setAutoFit(!ScalingBridge.autoFit)
                    }

                    ZethropolButton {
                        uiScale: ScalingBridge.effectiveScale
                        textScale: ScalingBridge.effectiveTextScale
                        objectName: "scale040Button"
                        text: "40%"
                        checked: Math.abs(ScalingBridge.userScaleMultiplier - 0.40) < 0.01
                        onClicked: ScalingBridge.setUserScaleMultiplier(0.40)
                    }

                    ZethropolButton {
                        uiScale: ScalingBridge.effectiveScale
                        textScale: ScalingBridge.effectiveTextScale
                        objectName: "scale050Button"
                        text: "50%"
                        checked: Math.abs(ScalingBridge.userScaleMultiplier - 0.50) < 0.01
                        onClicked: ScalingBridge.setUserScaleMultiplier(0.50)
                    }

                    ZethropolButton {
                        uiScale: ScalingBridge.effectiveScale
                        textScale: ScalingBridge.effectiveTextScale
                        objectName: "scale100Button"
                        text: "100%"
                        checked: Math.abs(ScalingBridge.userScaleMultiplier - 1.00) < 0.01
                        onClicked: ScalingBridge.setUserScaleMultiplier(1.00)
                    }

                    ZethropolButton {
                        uiScale: ScalingBridge.effectiveScale
                        textScale: ScalingBridge.effectiveTextScale
                        objectName: "textScale050Button"
                        text: "Yazı 50%"
                        checked: Math.abs(ScalingBridge.textScale - 0.50) < 0.01
                        onClicked: ScalingBridge.setTextScale(0.50)
                    }

                    ZethropolButton {
                        uiScale: ScalingBridge.effectiveScale
                        textScale: ScalingBridge.effectiveTextScale
                        objectName: "boxSmallButton"
                        text: "Küçük Kutu (260x200)"
                        onClicked: ScalingBridge.setContainerSize(260, 200)
                    }

                    ZethropolButton {
                        uiScale: ScalingBridge.effectiveScale
                        textScale: ScalingBridge.effectiveTextScale
                        objectName: "boxMediumButton"
                        text: "Orta Kutu (520x400)"
                        onClicked: ScalingBridge.setContainerSize(520, 400)
                    }

                    ZethropolButton {
                        uiScale: ScalingBridge.effectiveScale
                        textScale: ScalingBridge.effectiveTextScale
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
                        radius: ScalingBridge.px(12, 3)
                        color: "#0A1030"
                        border.width: 1
                        border.color: modelData.needsScroll ? "#7C4DFF" : "#2979FF"

                        ColumnLayout {
                            id: cardCol
                            anchors.fill: parent
                            anchors.margins: modelData.cardPadding
                            spacing: Math.max(3, modelData.itemSpacing - 2)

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
                                    text: Math.round(modelData.effectiveScale * 100) + "% / Yazı " + Math.round(modelData.effectiveTextScale * 100) + "%"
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
                                      + "px  •  İkon: " + modelData.iconSize + "px"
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
