import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import org.kde.kirigami as Kirigami

Window {
    id: detailWin
    objectName: "quakeDetailWindow"
    title: "Deprem Detayı — Zethropol OS"
    width: 740
    height: 560
    minimumWidth: 580
    minimumHeight: 440
    visible: false
    color: Kirigami.Theme.backgroundColor

    readonly property color themeBgBase: Kirigami.Theme.backgroundColor
    readonly property color themeBgSurface: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeTextMain: Kirigami.Theme.textColor
    readonly property color themeTextMuted: Kirigami.Theme.disabledTextColor
    readonly property color themeHighlightText: Kirigami.Theme.highlightedTextColor

    property var eventData: ({})
    property var allEventsList: []
    property bool forceFallbackMap: false
    property bool networkOffline: false
    property int mapReloadRevision: 0
    property string searchQuery: ""
    property bool copiedFeedback: false

    readonly property bool hasEventData: Boolean(eventData && eventData.eventId && String(eventData.eventId).length > 0)

    readonly property var filteredEventsList: {
        if (!allEventsList || allEventsList.length === 0) {
            return []
        }
        const q = searchQuery.trim().toLowerCase()
        if (q.length === 0) {
            return allEventsList
        }
        const out = []
        for (let i = 0; i < allEventsList.length; ++i) {
            const ev = allEventsList[i]
            const loc = String(ev.location || "").toLowerCase()
            const prov = String(ev.province || "").toLowerCase()
            const dist = String(ev.district || "").toLowerCase()
            if (loc.indexOf(q) !== -1 || prov.indexOf(q) !== -1 || dist.indexOf(q) !== -1) {
                out.push(ev)
            }
        }
        return out
    }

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

    function copyEventSummary() {
        if (!hasEventData) {
            return
        }
        const loc = eventData.location || eventData.province || "Konum bilinmiyor"
        const summary = "M" + mag.toFixed(1) + " (" + (eventData.magnitudeType || "ML") + ") — "
            + loc + " | "
            + (eventData.timestampTurkeyText || "—") + " (TRT) | "
            + "Derinlik: " + depthKm.toFixed(1) + " km | "
            + lat.toFixed(4) + "°N, " + lon.toFixed(4) + "°E | "
            + "Kaynak: " + (eventData.source || "AFAD")
        clipboardHelper.text = summary
        clipboardHelper.selectAll()
        clipboardHelper.copy()
        copiedFeedback = true
        copyFeedbackTimer.restart()
    }

    function openInOsm() {
        if (!hasEventData) {
            return
        }
        Qt.openUrlExternally("https://www.openstreetmap.org/?mlat=" + lat.toFixed(5)
                             + "&mlon=" + lon.toFixed(5) + "#map=9/"
                             + lat.toFixed(5) + "/" + lon.toFixed(5))
    }

    readonly property double lat: Number(eventData.latitude || 39.0)
    readonly property double lon: Number(eventData.longitude || 35.0)
    readonly property double mag: Number(eventData.magnitude || 0.0)
    readonly property double depthKm: Number(eventData.depthKm || 0.0)

    TextEdit {
        id: clipboardHelper
        visible: false
    }

    Timer {
        id: copyFeedbackTimer
        interval: 2000
        onTriggered: detailWin.copiedFeedback = false
    }

    Rectangle {
        anchors.fill: parent
        color: detailWin.themeBgBase

        RowLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 12

            // Left pane: All stored Turkey earthquakes (including M < 4.0), newest first
            Rectangle {
                objectName: "detailAllEventsPane"
                visible: detailWin.allEventsList && detailWin.allEventsList.length > 0
                Layout.preferredWidth: 230
                Layout.fillHeight: true
                radius: 12
                color: detailWin.themeBgSurface
                border.width: 1
                border.color: Qt.rgba(detailWin.themeAccent.r, detailWin.themeAccent.g, detailWin.themeAccent.b, 0.35)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 6

                    Text {
                        text: "Tüm Kayıtlar (" + detailWin.filteredEventsList.length
                              + (detailWin.searchQuery.trim().length > 0
                                 ? ("/" + (detailWin.allEventsList ? detailWin.allEventsList.length : 0))
                                 : "")
                              + ")"
                        textFormat: Text.PlainText
                        color: detailWin.themeAccent
                        font.pixelSize: 11
                        font.bold: true
                    }

                    TextField {
                        id: searchField
                        objectName: "detailSearchField"
                        Layout.fillWidth: true
                        implicitHeight: 28
                        placeholderText: "İl veya konum ara..."
                        font.pixelSize: 10
                        color: detailWin.themeTextMain
                        placeholderTextColor: detailWin.themeTextMuted
                        onTextChanged: detailWin.searchQuery = text
                        background: Rectangle {
                            radius: 7
                            color: detailWin.themeBgBase
                            border.width: 1
                            border.color: searchField.activeFocus
                                ? detailWin.themeAccent
                                : Qt.rgba(detailWin.themeAccent.r, detailWin.themeAccent.g, detailWin.themeAccent.b, 0.35)
                        }
                    }

                    ListView {
                        id: allEventsView
                        objectName: "detailAllEventsListView"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: detailWin.filteredEventsList

                        delegate: Rectangle {
                            id: allRow
                            required property var modelData
                            required property int index
                            readonly property bool isSelected: detailWin.eventData
                                && detailWin.eventData.eventId === modelData.eventId

                            objectName: "detailAllEventRow_" + index
                            width: allEventsView.width
                            height: 40
                            radius: 7
                            gradient: Gradient {
                                GradientStop {
                                    position: 0.0
                                    color: allRow.isSelected
                                        ? detailWin.themeAccent
                                        : (allMouse.containsMouse ? Qt.lighter(detailWin.themeBgSurface, 1.15) : detailWin.themeBgSurface)
                                }
                                GradientStop {
                                    position: 1.0
                                    color: allRow.isSelected
                                        ? Qt.darker(detailWin.themeAccent, 1.15)
                                        : detailWin.themeBgBase
                                }
                            }
                            border.width: 1
                            border.color: allRow.isSelected
                                ? detailWin.themeAccent
                                : (allMouse.containsMouse
                                   ? detailWin.themeAccent
                                   : Qt.rgba(detailWin.themeAccent.r, detailWin.themeAccent.g, detailWin.themeAccent.b, 0.25))

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                spacing: 6

                                Text {
                                    text: Number(allRow.modelData.magnitude || 0).toFixed(1)
                                    textFormat: Text.PlainText
                                    color: allRow.isSelected
                                        ? detailWin.themeHighlightText
                                        : (Number(allRow.modelData.magnitude || 0) >= 5.0
                                           ? "#EF4444"
                                           : (Number(allRow.modelData.magnitude || 0) >= 4.0
                                              ? "#F59E0B"
                                              : detailWin.themeAccent))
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
                                        color: allRow.isSelected ? detailWin.themeHighlightText : detailWin.themeTextMain
                                        font.pixelSize: 10
                                        font.bold: allRow.isSelected
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: allRow.modelData.timestampTurkeyText || ""
                                        textFormat: Text.PlainText
                                        color: allRow.isSelected
                                            ? Qt.rgba(detailWin.themeHighlightText.r, detailWin.themeHighlightText.g, detailWin.themeHighlightText.b, 0.85)
                                            : detailWin.themeTextMuted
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
                        GradientStop { position: 0.0; color: detailWin.themeBgSurface }
                        GradientStop { position: 1.0; color: detailWin.themeBgBase }
                    }
                    border.width: 1
                    border.color: Qt.rgba(detailWin.themeAccent.r, detailWin.themeAccent.g, detailWin.themeAccent.b, 0.40)

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 10

                        Rectangle {
                            Layout.preferredWidth: 56
                            Layout.preferredHeight: 38
                            radius: 9
                            color: detailWin.themeBgBase
                            border.width: 1.5
                            border.color: detailWin.mag >= 5.0
                                ? "#EF4444"
                                : (detailWin.mag >= 4.0 ? "#F59E0B" : detailWin.themeAccent)

                            Text {
                                objectName: "detailMagnitudeLabel"
                                anchors.centerIn: parent
                                text: detailWin.mag.toFixed(1)
                                textFormat: Text.PlainText
                                color: detailWin.mag >= 5.0
                                    ? "#EF4444"
                                    : (detailWin.mag >= 4.0 ? "#F59E0B" : detailWin.themeAccent)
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
                                color: detailWin.themeTextMain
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
                                color: detailWin.themeTextMuted
                                font.pixelSize: 11
                            }
                        }

                        ZethropolButton {
                            objectName: "detailCopyButton"
                            text: detailWin.copiedFeedback ? "Kopyalandı ✓" : "Kopyala"
                            tone: "secondary"
                            enabled: detailWin.hasEventData
                            onClicked: detailWin.copyEventSummary()
                        }

                        ZethropolButton {
                            objectName: "detailOpenOsmButton"
                            text: "OSM"
                            tone: "secondary"
                            enabled: detailWin.hasEventData
                            onClicked: detailWin.openInOsm()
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
                    color: detailWin.themeBgSurface
                    border.width: 1
                    border.color: Qt.rgba(detailWin.themeAccent.r, detailWin.themeAccent.g, detailWin.themeAccent.b, 0.30)

                    GridLayout {
                        id: metaGrid
                        anchors.fill: parent
                        anchors.margins: 8
                        columns: 2
                        rowSpacing: 6
                        columnSpacing: 14

                        Text { text: "Derinlik: " + detailWin.depthKm.toFixed(1) + " km"; textFormat: Text.PlainText; color: detailWin.themeTextMain; font.pixelSize: 11 }
                        Text { text: "Büyüklük Türü: " + (detailWin.eventData.magnitudeType || "—"); textFormat: Text.PlainText; color: detailWin.themeTextMain; font.pixelSize: 11 }
                        Text { text: "Enlem: " + detailWin.lat.toFixed(4) + "°N"; textFormat: Text.PlainText; color: detailWin.themeTextMain; font.pixelSize: 11 }
                        Text { text: "Boylam: " + detailWin.lon.toFixed(4) + "°E"; textFormat: Text.PlainText; color: detailWin.themeTextMain; font.pixelSize: 11 }
                        Text { text: "Kaynak: " + (detailWin.eventData.source || "AFAD"); textFormat: Text.PlainText; color: detailWin.themeTextMuted; font.pixelSize: 11 }
                        Text { objectName: "detailEventIdLabel"; text: "Olay ID: " + (detailWin.eventData.eventId || "—"); textFormat: Text.PlainText; color: detailWin.themeTextMuted; font.pixelSize: 11 }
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
                    color: detailWin.themeBgSurface
                    border.width: 1
                    border.color: Qt.rgba(detailWin.themeAccent.r, detailWin.themeAccent.g, detailWin.themeAccent.b, 0.40)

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
                            GradientStop { position: 0.0; color: detailWin.themeBgSurface }
                            GradientStop { position: 1.0; color: detailWin.themeBgBase }
                        }

                        ColumnLayout {
                            anchors.centerIn: parent
                            spacing: 8

                            Rectangle {
                                Layout.alignment: Qt.AlignHCenter
                                width: 44
                                height: 44
                                radius: 22
                                color: Qt.rgba(detailWin.themeAccent.r, detailWin.themeAccent.g, detailWin.themeAccent.b, 0.18)
                                border.width: 2
                                border.color: detailWin.themeAccent
                                Text {
                                    anchors.centerIn: parent
                                    text: "◎"
                                    textFormat: Text.PlainText
                                    color: detailWin.themeAccent
                                    font.pixelSize: 20
                                }
                            }

                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: detailWin.eventData.location || detailWin.eventData.province || "Merkez Üssü"
                                textFormat: Text.PlainText
                                color: detailWin.themeTextMain
                                font.pixelSize: 13
                                font.bold: true
                            }

                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: "M" + detailWin.mag.toFixed(1) + " • "
                                      + detailWin.lat.toFixed(4) + "°N, " + detailWin.lon.toFixed(4) + "°E • Derinlik: "
                                      + detailWin.depthKm.toFixed(1) + " km"
                                textFormat: Text.PlainText
                                color: detailWin.themeTextMain
                                font.pixelSize: 11
                            }

                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: "Harita şu anda kullanılamıyor (çevrimdışı veya karo yükleme hatası)"
                                textFormat: Text.PlainText
                                color: detailWin.themeTextMuted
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
                        color: Qt.rgba(detailWin.themeBgBase.r, detailWin.themeBgBase.g, detailWin.themeBgBase.b, 0.85)
                        border.width: 1
                        border.color: Qt.rgba(detailWin.themeAccent.r, detailWin.themeAccent.g, detailWin.themeAccent.b, 0.45)
                        implicitWidth: osmLbl.implicitWidth + 10
                        implicitHeight: osmLbl.implicitHeight + 4

                        Text {
                            id: osmLbl
                            anchors.centerIn: parent
                            text: "© OpenStreetMap contributors"
                            textFormat: Text.PlainText
                            color: detailWin.themeTextMain
                            font.pixelSize: 9
                        }
                    }
                }
            }
        }
    }
}
