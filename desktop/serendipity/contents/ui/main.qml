import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.zethropol.serendipity 1.0

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: (Plasmoid.formFactor === PlasmaCore.Types.Horizontal
                              || Plasmoid.formFactor === PlasmaCore.Types.Vertical)
        ? compactRepresentation
        : fullRepresentation

    SerendipityModel {
        id: serendipityModel
        objectName: "serendipityModel"
    }

    compactRepresentation: CompactRepresentation {
        model: serendipityModel
        onToggleRequested: root.expanded = !root.expanded
    }

    fullRepresentation: FullRepresentation {
        model: serendipityModel
        showCoordinates: Plasmoid.configuration.showCoordinates !== undefined
            ? Plasmoid.configuration.showCoordinates : true
        showAttribution: Plasmoid.configuration.showAttribution !== undefined
            ? Plasmoid.configuration.showAttribution : true
        cardOpacity: Plasmoid.configuration.cardOpacity !== undefined
            ? Plasmoid.configuration.cardOpacity : 92
    }
}
