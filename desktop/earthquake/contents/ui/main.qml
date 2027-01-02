import QtQuick
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.kde.notification
import org.zethropol.earthquake 1.0

PlasmoidItem {
    id: root
    objectName: "zethropolEarthquakeRoot"

    Plasmoid.title: "Zethropol Türkiye Deprem Takip"
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground

    readonly property bool isPanelFormFactor: Plasmoid.formFactor === PlasmaCore.Types.Horizontal
        || Plasmoid.formFactor === PlasmaCore.Types.Vertical
    readonly property int refreshIntervalMs: Math.max(10, Number(Plasmoid.configuration.refreshIntervalSeconds || 30)) * 1000
    readonly property double surfaceOpacity: Number(Plasmoid.configuration.surfaceOpacity || 0.92)

    preferredRepresentation: root.isPanelFormFactor ? compactRepresentation : fullRepresentation

    EarthquakeModel {
        id: earthquakeSource
        notificationsEnabled: Boolean(Plasmoid.configuration.notificationsEnabled !== undefined
                                      ? Plasmoid.configuration.notificationsEnabled : true)
        notifyMinMagnitude: Number(Plasmoid.configuration.notifyMinMagnitude || 5.0)

        onSignificantEarthquakeDetected: function(eventId, magnitude, magnitudeType, location, turkeyTimeText) {
            quakeNotify.title = "Deprem Uyarısı — M" + magnitude.toFixed(1)
                                + (magnitudeType.length > 0 ? (" " + magnitudeType) : "")
            quakeNotify.text = location + " (" + turkeyTimeText + ")"
            quakeNotify.sendEvent()
        }
    }

    Notification {
        id: quakeNotify
        componentName: "plasma_workspace"
        eventId: "notification"
        iconName: "dialog-warning"
    }

    QuakeDetailWindow {
        id: detailWindow
        networkOffline: earthquakeSource.systemOffline
        allEventsList: earthquakeSource.allEvents
    }

    Timer {
        id: refreshTimer
        interval: root.refreshIntervalMs
        running: root.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: earthquakeSource.refresh()
    }

    compactRepresentation: CompactRepresentation {
        quakeModel: earthquakeSource
        onToggleRequested: root.expanded = !root.expanded
    }

    fullRepresentation: FullRepresentation {
        quakeModel: earthquakeSource
        surfaceOpacity: root.surfaceOpacity
        onRefreshRequested: earthquakeSource.refresh()
        onDetailRequested: function(rowIndex) {
            detailWindow.eventData = earthquakeSource.getEventAt(rowIndex)
            detailWindow.visible = true
            detailWindow.raise()
        }
        onAllDetailsRequested: {
            if (earthquakeSource.allEvents.length === 0) {
                return
            }
            detailWindow.eventData = earthquakeSource.getAllEventAt(0)
            detailWindow.visible = true
            detailWindow.raise()
        }
    }
}
