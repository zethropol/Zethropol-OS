import QtQuick
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.zethropol.quicklaunch 1.0

PlasmoidItem {
    id: root
    objectName: "zethropolQuickLaunchRoot"

    readonly property bool isPlanarDesktop: Plasmoid.formFactor === PlasmaCore.Types.Planar
    readonly property bool isPanelFormFactor: Plasmoid.formFactor === PlasmaCore.Types.Horizontal
        || Plasmoid.formFactor === PlasmaCore.Types.Vertical
    readonly property bool useCustomGlassBackground: {
        if (!Plasmoid.configuration || Plasmoid.configuration.useCustomGlassBackground === undefined)
            return true
        return Boolean(Plasmoid.configuration.useCustomGlassBackground)
    }

    Plasmoid.title: "Zethropol Hızlı Başlat"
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

    readonly property bool activeAutoFitScale: {
        if (!Plasmoid.configuration || Plasmoid.configuration.autoFitScale === undefined)
            return true
        return Boolean(Plasmoid.configuration.autoFitScale)
    }

    readonly property real activeScaleFactor: {
        if (!Plasmoid.configuration || Plasmoid.configuration.scaleMultiplierPercent === undefined)
            return 1.0
        const v = Number(Plasmoid.configuration.scaleMultiplierPercent)
        return Number.isFinite(v) ? Math.max(0.40, Math.min(1.50, v / 100.0)) : 1.0
    }

    readonly property real activeTextScale: {
        if (!Plasmoid.configuration || Plasmoid.configuration.textScalePercent === undefined)
            return 1.0
        const v = Number(Plasmoid.configuration.textScalePercent)
        return Number.isFinite(v) ? Math.max(0.40, Math.min(1.50, v / 100.0)) : 1.0
    }

    readonly property alias launcherModelRef: launcherSource

    QuickLaunchModel {
        id: launcherSource
        objectName: "quickLaunchModel"
    }

    compactRepresentation: CompactRepresentation {
        objectName: "quickLaunchCompactRepresentation"
        launcherModel: root.launcherModelRef
        onToggleRequested: root.expanded = !root.expanded
    }

    fullRepresentation: FullRepresentation {
        objectName: "quickLaunchFullRepresentation"
        launcherModel: root.launcherModelRef
        isDesktopCard: !root.isPanelFormFactor
        surfaceOpacity: root.activeSurfaceOpacity
        autoFitScale: root.activeAutoFitScale
        scaleFactor: root.activeScaleFactor
        textScale: root.activeTextScale
    }
}
