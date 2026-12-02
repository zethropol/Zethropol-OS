import QtQuick
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.zethropol.quickaccess 1.0

PlasmoidItem {
    id: root
    objectName: "zethropolQuickAccessRoot"

    readonly property bool isPlanarDesktop: Plasmoid.formFactor === PlasmaCore.Types.Planar
    readonly property bool isPanelFormFactor: Plasmoid.formFactor === PlasmaCore.Types.Horizontal
        || Plasmoid.formFactor === PlasmaCore.Types.Vertical
    readonly property bool useCustomGlassBackground: {
        if (!Plasmoid.configuration || Plasmoid.configuration.useCustomGlassBackground === undefined)
            return true
        return Boolean(Plasmoid.configuration.useCustomGlassBackground)
    }

    Plasmoid.title: "Zethropol Hızlı Erişim"
    Plasmoid.backgroundHints: root.useCustomGlassBackground
        ? PlasmaCore.Types.NoBackground
        : PlasmaCore.Types.DefaultBackground

    preferredRepresentation: root.isPanelFormFactor ? compactRepresentation : fullRepresentation

    readonly property real desktopOpacityFactor: {
        if (!Plasmoid.configuration || Plasmoid.configuration.desktopOpacity === undefined)
            return 0.90
        const v = Number(Plasmoid.configuration.desktopOpacity)
        return Number.isFinite(v) ? Math.max(0.45, Math.min(1.0, v / 100.0)) : 0.90
    }

    readonly property real popupOpacityFactor: {
        if (!Plasmoid.configuration || Plasmoid.configuration.popupOpacity === undefined)
            return 0.95
        const v = Number(Plasmoid.configuration.popupOpacity)
        return Number.isFinite(v) ? Math.max(0.55, Math.min(1.0, v / 100.0)) : 0.95
    }

    readonly property real activeSurfaceOpacity: root.isPlanarDesktop
        ? root.desktopOpacityFactor
        : root.popupOpacityFactor

    readonly property string activeScalingProfile: {
        if (!Plasmoid.configuration || Plasmoid.configuration.scalingProfile === undefined)
            return "auto"
        return String(Plasmoid.configuration.scalingProfile || "auto")
    }

    readonly property alias accessModelRef: accessSource

    QuickAccessModel {
        id: accessSource
        objectName: "quickAccessModel"
        hideMissing: Plasmoid.configuration && Plasmoid.configuration.hideMissingPaths !== undefined
            ? Boolean(Plasmoid.configuration.hideMissingPaths)
            : false
    }

    compactRepresentation: CompactRepresentation {
        objectName: "quickAccessCompactRepresentation"
        accessModel: root.accessModelRef
        onToggleRequested: root.expanded = !root.expanded
    }

    fullRepresentation: FullRepresentation {
        objectName: "quickAccessFullRepresentation"
        accessModel: root.accessModelRef
        isDesktopCard: !root.isPanelFormFactor
        surfaceOpacity: root.activeSurfaceOpacity
        scalingProfile: root.activeScalingProfile
    }
}
