import QtQuick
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
            value: "Zethropol-Earthquake/0.1 (Zethropol OS)"
        }
    }

    Map {
        id: map
        objectName: "quakeLocationMap"
        anchors.fill: parent
        plugin: osmPlugin
        center: QtPositioning.coordinate(mapRoot.centerLat, mapRoot.centerLon)
        zoomLevel: 8

        MapQuickItem {
            coordinate: QtPositioning.coordinate(mapRoot.centerLat, mapRoot.centerLon)
            anchorPoint.x: marker.width / 2
            anchorPoint.y: marker.height / 2
            sourceItem: Rectangle {
                id: marker
                width: 24
                height: 24
                radius: 12
                color: mapRoot.magnitude >= 5.0 ? "#CCEF4444" : "#CC00E5FF"
                border.width: 2
                border.color: "#FFFFFF"
            }
        }
    }
}
