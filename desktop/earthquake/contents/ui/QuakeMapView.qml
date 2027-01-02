import QtQuick
import QtQuick.Layouts
import QtLocation
import QtPositioning

Item {
    id: mapRoot
    property double centerLat: 39.0
    property double centerLon: 35.0
    property double magnitude: 0.0
    property bool simulatedMapError: false

    readonly property bool hasMapError: simulatedMapError
        || (map.error !== Map.NoError)
        || !osmPlugin.supportsMapping()
    readonly property string mapErrorText: simulatedMapError
        ? "Harita karoları yüklenemedi"
        : map.errorString

    Plugin {
        id: osmPlugin
        name: "osm"
        PluginParameter {
            name: "osm.useragent"
            value: "Zethropol-Earthquake/0.2 (Zethropol OS)"
        }
    }

    Map {
        id: map
        objectName: "quakeLocationMap"
        anchors.fill: parent
        plugin: osmPlugin
        center: QtPositioning.coordinate(mapRoot.centerLat, mapRoot.centerLon)
        zoomLevel: 8
        minimumZoomLevel: 4
        maximumZoomLevel: 16

        WheelHandler {
            id: wheelHandler
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            rotationScale: 1 / 120
            property: "zoomLevel"
        }

        DragHandler {
            id: dragHandler
            target: null
            onTranslationChanged: function(delta) {
                map.pan(-delta.x, -delta.y)
            }
        }

        MapQuickItem {
            coordinate: QtPositioning.coordinate(mapRoot.centerLat, mapRoot.centerLon)
            anchorPoint.x: marker.width / 2
            anchorPoint.y: marker.height / 2
            sourceItem: Rectangle {
                id: marker
                width: Math.max(20, Math.min(36, 16 + mapRoot.magnitude * 3))
                height: width
                radius: width / 2
                color: mapRoot.magnitude >= 5.0
                    ? "#CCEF4444"
                    : (mapRoot.magnitude >= 4.0 ? "#CCF59E0B" : "#CC38BDF8")
                border.width: 2
                border.color: "#FFFFFF"
            }
        }
    }

    ColumnLayout {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 8
        spacing: 4

        ZethropolButton {
            objectName: "mapZoomInButton"
            text: "+"
            implicitWidth: 28
            implicitHeight: 28
            onClicked: map.zoomLevel = Math.min(map.maximumZoomLevel, map.zoomLevel + 1)
        }

        ZethropolButton {
            objectName: "mapZoomOutButton"
            text: "−"
            implicitWidth: 28
            implicitHeight: 28
            onClicked: map.zoomLevel = Math.max(map.minimumZoomLevel, map.zoomLevel - 1)
        }
    }
}
