import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Item {
    id: fullRoot

    property var model: null
    property bool showCoordinates: true
    property bool showAttribution: true
    property int cardOpacity: 92

    readonly property real effectiveOpacity: Math.max(0.15, Math.min(1.0, cardOpacity / 100.0))

    readonly property var loc: (model && model.currentLocation) ? model.currentLocation : ({})
    readonly property string locName: loc.name ? String(loc.name) : "Keşif hazırlanıyor..."
    readonly property string locCountry: loc.country ? String(loc.country) : ""
    readonly property string locCategory: (model && loc.category) ? model.categoryLabelTr(String(loc.category)) : ""
    readonly property double locLat: loc.latitude !== undefined ? Number(loc.latitude) : 0.0
    readonly property double locLon: loc.longitude !== undefined ? Number(loc.longitude) : 0.0
    readonly property int locZoom: (loc.imagery && loc.imagery.zoomLevel !== undefined) ? Number(loc.imagery.zoomLevel) : 8
    readonly property string locAttribution: (loc.imagery && loc.imagery.attribution) ? String(loc.imagery.attribution) : "NASA GIBS"
    readonly property string locInfoUrl: loc.infoUrl ? String(loc.infoUrl) : ""
    readonly property bool isCompactWidth: width < 320

    Layout.minimumWidth: 260
    Layout.minimumHeight: 310
    Layout.preferredWidth: 396
    Layout.preferredHeight: 430
    implicitWidth: 396
    implicitHeight: 430

    Rectangle {
        id: surface
        anchors.fill: parent
        radius: 14
        color: Qt.rgba(5 / 255, 10 / 255, 24 / 255, fullRoot.effectiveOpacity)
        border.width: 1
        border.color: Qt.rgba(42 / 255, 68 / 255, 138 / 255, Math.max(0.35, fullRoot.effectiveOpacity))
        clip: true

        ColumnLayout {
            anchors { fill: parent; margins: fullRoot.isCompactWidth ? 10 : 12 }
            spacing: 8

            // 1. Header
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.Label {
                    text: "KÖR UÇUŞ"
                    color: "#00E5FF"
                    font.pixelSize: 10
                    font.bold: true
                    font.letterSpacing: 1.2
                }

                Rectangle {
                    visible: fullRoot.locCategory.length > 0
                    radius: 6
                    color: "#111D3E"
                    border.width: 1
                    border.color: "#2A448A"
                    implicitWidth: catLabel.implicitWidth + 12
                    implicitHeight: catLabel.implicitHeight + 4

                    Controls.Label {
                        id: catLabel
                        anchors.centerIn: parent
                        text: fullRoot.locCategory
                        color: "#C4D4EC"
                        font.pixelSize: 10
                    }
                }

                Item { Layout.fillWidth: true }

                Controls.Label {
                    visible: fullRoot.model !== null && fullRoot.model.catalogSize > 0
                    text: fullRoot.model ? (fullRoot.model.shownCount + "/" + fullRoot.model.catalogSize) : ""
                    color: "#8E9FB8"
                    font.pixelSize: 10
                }
            }

            // 2. Satellite Imagery Viewport
            Rectangle {
                id: imageFrame
                objectName: "satelliteImageFrame"
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(130, Math.min(230, fullRoot.height * 0.44))
                radius: 10
                color: "#0B132B"
                border.width: 1
                border.color: "#1E3469"
                clip: true

                Image {
                    id: satImage
                    objectName: "satelliteImage"
                    anchors.fill: parent
                    source: (fullRoot.model && fullRoot.model.imageAvailable) ? fullRoot.model.currentImageUrl : ""
                    fillMode: Image.PreserveAspectCrop
                    smooth: true
                    mipmap: true
                    asynchronous: true
                    cache: false
                    visible: status === Image.Ready
                }

                // Graceful fallback / loading state when image is unavailable
                ColumnLayout {
                    anchors.centerIn: parent
                    width: parent.width - 24
                    spacing: 4
                    visible: satImage.status !== Image.Ready

                    Controls.Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: fullRoot.locLat.toFixed(3) + "°, " + fullRoot.locLon.toFixed(3) + "°"
                        color: "#00E5FF"
                        font.pixelSize: 13
                        font.bold: true
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: (fullRoot.model && fullRoot.model.imageStatusText.length > 0)
                            ? fullRoot.model.imageStatusText
                            : "Uydu görüntüsü kullanılamıyor"
                        color: "#8E9FB8"
                        font.pixelSize: 11
                    }
                }

                // Bottom subtle overlay for coordinates & attribution
                Rectangle {
                    visible: fullRoot.showCoordinates || fullRoot.showAttribution
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: 24
                    color: Qt.rgba(5 / 255, 10 / 255, 24 / 255, 0.72)

                    RowLayout {
                        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                        spacing: 6

                        Controls.Label {
                            visible: fullRoot.showCoordinates
                            text: fullRoot.locLat.toFixed(3) + "°, " + fullRoot.locLon.toFixed(3) + "°"
                            color: "#C4D4EC"
                            font.pixelSize: 10
                        }

                        Item { Layout.fillWidth: true }

                        Controls.Label {
                            visible: fullRoot.showAttribution
                            text: fullRoot.locAttribution
                            color: "#8E9FB8"
                            font.pixelSize: 9
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            // 3. Location Title & Country
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.Label {
                    objectName: "locationNameLabel"
                    Layout.fillWidth: true
                    text: fullRoot.locName
                    color: "#FFFFFF"
                    font.pixelSize: fullRoot.isCompactWidth ? 13 : 15
                    font.bold: true
                    elide: Text.ElideRight
                }

                Controls.Label {
                    objectName: "locationCountryLabel"
                    visible: fullRoot.locCountry.length > 0
                    text: fullRoot.locCountry
                    color: "#00E5FF"
                    font.pixelSize: 11
                    font.bold: true
                }
            }

            // 4. Exactly Two Turkish Sentences Summary
            Controls.Label {
                objectName: "locationSummaryLabel"
                Layout.fillWidth: true
                Layout.fillHeight: true
                text: fullRoot.model ? fullRoot.model.currentSummary : ""
                color: "#D8E4F8"
                font.pixelSize: fullRoot.isCompactWidth ? 11 : 12
                lineHeight: 1.3
                wrapMode: Text.WordWrap
                elide: Text.ElideRight
                verticalAlignment: Text.AlignTop
            }

            // 5. Action Bar
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.Button {
                    objectName: "discoverNextButton"
                    Layout.fillWidth: true
                    implicitHeight: 32
                    text: "Yeni Keşif"
                    onClicked: {
                        if (fullRoot.model) {
                            fullRoot.model.discoverNext()
                        }
                    }
                    contentItem: Controls.Label {
                        text: parent.text
                        color: "#050A18"
                        font.pixelSize: 12
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 8
                        color: parent.down ? "#2979FF" : "#00E5FF"
                        border.width: 1
                        border.color: "#C4D4EC"
                    }
                }

                Controls.Button {
                    objectName: "openMapButton"
                    implicitHeight: 32
                    text: "Haritada Aç"
                    onClicked: {
                        if (fullRoot.model) {
                            Qt.openUrlExternally(fullRoot.model.buildMapUrl(fullRoot.locLat, fullRoot.locLon, fullRoot.locZoom))
                        }
                    }
                    contentItem: Controls.Label {
                        text: parent.text
                        color: "#E8F0FF"
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 8
                        color: "#111D3E"
                        border.width: 1
                        border.color: "#2A448A"
                    }
                }

                Controls.Button {
                    objectName: "openSourceButton"
                    visible: fullRoot.locInfoUrl.length > 0 && !fullRoot.isCompactWidth
                    implicitHeight: 32
                    text: "Kaynak"
                    onClicked: Qt.openUrlExternally(fullRoot.locInfoUrl)
                    contentItem: Controls.Label {
                        text: parent.text
                        color: "#C4D4EC"
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 8
                        color: "#0B132B"
                        border.width: 1
                        border.color: "#2A448A"
                    }
                }
            }
        }
    }
}
