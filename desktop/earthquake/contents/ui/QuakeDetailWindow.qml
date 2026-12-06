import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Window {
    id: detailWin
    objectName: "quakeDetailWindow"
    title: "Deprem Detayı — Zethropol OS"
    width: 720
    height: 540
    minimumWidth: 560
    minimumHeight: 440
    visible: false
    color: "#050818"

    property var eventData: ({})
    property var allEventsList: []
    property bool forceFallbackMap: false
    property bool networkOffline: false
    property int mapReloadRevision: 0

    readonly property bool mapItemHasError: mapLoader.item !== null
        && Boolean(mapLoader.item.hasMapError)
    readonly property bool showFallbackMap: forceFallbackMap
        || networkOffline
        || mapLoader.status !== Loader.Ready
        || mapItemHasError

    function retryMapLoad() {
        if (forceFallbackMap || networkOffline || !visible) {
            return
        }
        mapReloadRevision += 1
        mapLoader.active = false
        mapLoader.active = Qt.binding(function() {
            return detailWin.visible && !detailWin.forceFallbackMap && !detailWin.networkOffline
        })
    }

    readonly property double lat: Number(eventData.latitude || 39.0)
    readonly property double lon: Number(eventData.longitude || 35.0)
    readonly property double mag: Number(eventData.magnitude || 0.0)
    readonly property double depthKm: Number(eventData.depthKm || 0.0)

    Rectangle {
        anchors.fill: parent
        color: "#050818"


        RowLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 12

            // Left pane: All stored Turkey earthquakes (including M < 4.0), newest first
            Rectangle {
                objectName: "detailAllEventsPane"
                visible: detailWin.allEventsList && detailWin.allEventsList.length > 0
                Layout.preferredWidth: 220
                Layout.fillHeight: true
                radius: 12
                color: "#080E29"
                border.width: 1
                border.color: "#223873"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 6

                    Text {
                        text: "Tüm Kayıtlar (" + (detailWin.allEventsList ? detailWin.allEventsList.length : 0) + ")"
                        textFormat: Text.PlainText
                        color: "#00E5FF"
                        font.pixelSize: 11
                        font.bold: true
                    }

                    ListView {
                        id: allEventsView
                        objectName: "detailAllEventsListView"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: detailWin.allEventsList

                        delegate: Rectangle {
                            id: allRow
                            required property var modelData
                            required property int index
                            readonly property bool isSelected: detailWin.eventData
                                && detailWin.eventData.eventId === modelData.eventId

                            objectName: "detailAllEventRow_" + index
                            width: allEventsView.width
                            height: 38
                            radius: 7
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: isSelected ? "#EAF2FF" : (allMouse.containsMouse ? "#17275E" : "#0E173D") }
                                GradientStop { position: 1.0; color: isSelected ? "#C6D8F0" : (allMouse.containsMouse ? "#0E1944" : "#080E29") }
                            }
                            border.width: 1
                            border.color: isSelected ? "#00E5FF" : (allMouse.containsMouse ? "#2979FF" : "#1D3166")

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                spacing: 6

                                Text {
                                    text: Number(allRow.modelData.magnitude || 0).toFixed(1)
                                    textFormat: Text.PlainText
                                    color: allRow.isSelected ? "#050818" : (Number(allRow.modelData.magnitude || 0) >= 4.0 ? "#F59E0B" : "#00E5FF")
                                    font.pixelSize: 11
                                    font.bold: true
                                    Layout.preferredWidth: 28
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Text {
                                        Layout.fillWidth: true
                                        text: allRow.modelData.location || allRow.modelData.province || "—"
                                        textFormat: Text.PlainText
                                        color: allRow.isSelected ? "#050818" : "#EAF2FF"
                                        font.pixelSize: 10
                                        font.bold: allRow.isSelected
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: allRow.modelData.timestampTurkeyText || ""
                                        textFormat: Text.PlainText
                                        color: allRow.isSelected ? "#1E3A5F" : "#8FA8CC"
                                        font.pixelSize: 8
                                        elide: Text.ElideRight
                                    }
                                }
                            }

                            MouseArea {
                                id: allMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: detailWin.eventData = allRow.modelData
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

            // Header summary
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 58
                radius: 12
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#0E173D" }
                    GradientStop { position: 1.0; color: "#080E29" }
                }
                border.width: 1
                border.color: "#29458C"

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 10

                    Rectangle {
                        Layout.preferredWidth: 56
                        Layout.preferredHeight: 38
                        radius: 9
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: "#EAF2FF" }
                            GradientStop { position: 1.0; color: "#C6D8F0" }
                        }
                        border.width: 1
                        border.color: "#00E5FF"

                        Text {
                            objectName: "detailMagnitudeLabel"
                            anchors.centerIn: parent
                            text: detailWin.mag.toFixed(1)
                            textFormat: Text.PlainText
                            color: "#050818"
                            font.pixelSize: 16
                            font.bold: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            objectName: "detailLocationLabel"
                            Layout.fillWidth: true
                            text: detailWin.eventData.location || detailWin.eventData.province || "Konum bilinmiyor"
                            textFormat: Text.PlainText
                            color: "#FFFFFF"
                            font.pixelSize: 14
                            font.bold: true
                            elide: Text.ElideRight
                        }
                        Text {
                            objectName: "detailTimeLabel"
                            text: (detailWin.eventData.timestampTurkeyText || "—")
                                  + " (TRT) • "
                                  + (detailWin.eventData.magnitudeType || "ML")
                            textFormat: Text.PlainText
                            color: "#B8D8FF"
                            font.pixelSize: 11
                        }
                    }

                    ZethropolButton {
                        objectName: "detailCloseButton"
                        text: "Kapat"
                        onClicked: detailWin.visible = false
                    }
                }
            }

            // Metadata grid
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: metaGrid.implicitHeight + 16
                radius: 11
                color: "#080E29"
                border.width: 1
                border.color: "#223873"

                GridLayout {
                    id: metaGrid
                    anchors.fill: parent
                    anchors.margins: 8
                    columns: 2
                    rowSpacing: 6
                    columnSpacing: 14

                    Text { text: "Derinlik: " + detailWin.depthKm.toFixed(1) + " km"; textFormat: Text.PlainText; color: "#EAF2FF"; font.pixelSize: 11 }
                    Text { text: "Büyüklük Türü: " + (detailWin.eventData.magnitudeType || "—"); textFormat: Text.PlainText; color: "#EAF2FF"; font.pixelSize: 11 }
                    Text { text: "Enlem: " + detailWin.lat.toFixed(4) + "°N"; textFormat: Text.PlainText; color: "#B8D8FF"; font.pixelSize: 11 }
                    Text { text: "Boylam: " + detailWin.lon.toFixed(4) + "°E"; textFormat: Text.PlainText; color: "#B8D8FF"; font.pixelSize: 11 }
                    Text { text: "Kaynak: " + (detailWin.eventData.source || "AFAD"); textFormat: Text.PlainText; color: "#9FB8DC"; font.pixelSize: 11 }
                    Text { objectName: "detailEventIdLabel"; text: "Olay ID: " + (detailWin.eventData.eventId || "—"); textFormat: Text.PlainText; color: "#9FB8DC"; font.pixelSize: 11 }
                }
            }

            // Lazy-loaded interactive map container with graceful offline/unavailable fallback
            Rectangle {
                id: mapContainer
                objectName: "detailMapContainer"
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                clip: true
                color: "#080E29"
                border.width: 1
                border.color: "#29458C"

                Loader {
                    id: mapLoader
                    objectName: "detailMapLoader"
                    anchors.fill: parent
                    active: detailWin.visible && !detailWin.forceFallbackMap && !detailWin.networkOffline
                    visible: !detailWin.showFallbackMap
                    sourceComponent: Qt.createComponent("QuakeMapView.qml")
                    onLoaded: {
                        if (item) {
                            item.centerLat = Qt.binding(function() { return detailWin.lat })
                            item.centerLon = Qt.binding(function() { return detailWin.lon })
                            item.magnitude = Qt.binding(function() { return detailWin.mag })
                        }
                    }
                }

                // Graceful fallback view when map plugin is unavailable, offline, or tile loading fails
                Rectangle {
                    id: fallbackMapView
                    objectName: "detailMapFallbackView"
                    anchors.fill: parent
                    visible: detailWin.showFallbackMap
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#0E173D" }
                        GradientStop { position: 1.0; color: "#050818" }
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 8

                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            width: 44
                            height: 44
                            radius: 22
                            color: "#1B2D6B"
                            border.width: 2
                            border.color: "#00E5FF"
                            Text {
                                anchors.centerIn: parent
                                text: "◎"
                                textFormat: Text.PlainText
                                color: "#00E5FF"
                                font.pixelSize: 20
                            }
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: detailWin.eventData.location || detailWin.eventData.province || "Merkez Üssü"
                            textFormat: Text.PlainText
                            color: "#FFFFFF"
                            font.pixelSize: 13
                            font.bold: true
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "M" + detailWin.mag.toFixed(1) + " • "
                                  + detailWin.lat.toFixed(4) + "°N, " + detailWin.lon.toFixed(4) + "°E • Derinlik: "
                                  + detailWin.depthKm.toFixed(1) + " km"
                            textFormat: Text.PlainText
                            color: "#B8D8FF"
                            font.pixelSize: 11
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Harita şu anda kullanılamıyor (çevrimdışı veya karo yükleme hatası)"
                            textFormat: Text.PlainText
                            color: "#8FA8CC"
                            font.pixelSize: 10
                        }

                        ZethropolButton {
                            objectName: "retryMapButton"
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 4
                            text: "Haritayı Tekrar Dene"
                            tone: "primary"
                            enabled: !detailWin.networkOffline && !detailWin.forceFallbackMap
                            onClicked: detailWin.retryMapLoad()
                        }
                    }
                }

                // OSM attribution badge (visible only when the live map is displayed)
                Rectangle {
                    objectName: "osmAttributionBadge"
                    visible: !detailWin.showFallbackMap
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 8
                    radius: 5
                    color: "#CC050818"
                    border.width: 1
                    border.color: "#29458C"
                    implicitWidth: osmLbl.implicitWidth + 10
                    implicitHeight: osmLbl.implicitHeight + 4

                    Text {
                        id: osmLbl
                        anchors.centerIn: parent
                        text: "© OpenStreetMap contributors"
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 9
                    }
                }
            }
            }
        }
    }
}
