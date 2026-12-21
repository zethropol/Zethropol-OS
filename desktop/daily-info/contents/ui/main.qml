import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.zethropol.dailyinfo 1.0

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    Plasmoid.status: dailyController.cardVisible
        ? PlasmaCore.Types.ActiveStatus
        : PlasmaCore.Types.HiddenStatus
    preferredRepresentation: (Plasmoid.formFactor === PlasmaCore.Types.Horizontal
                              || Plasmoid.formFactor === PlasmaCore.Types.Vertical)
        ? compactRepresentation
        : fullRepresentation

    DailyInfoController {
        id: dailyController
        objectName: "dailyInfoController"
    }

    compactRepresentation: CompactRepresentation {
        controller: dailyController
        onToggleRequested: root.expanded = !root.expanded
    }

    fullRepresentation: FullRepresentation {
        controller: dailyController
        cardOpacity: Plasmoid.configuration.cardOpacity !== undefined
            ? Plasmoid.configuration.cardOpacity : 92
    }
}
