import QtQuick
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.zethropol.birthday 1.0

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: (Plasmoid.formFactor === PlasmaCore.Types.Horizontal
                              || Plasmoid.formFactor === PlasmaCore.Types.Vertical)
        ? compactRepresentation
        : fullRepresentation

    BirthdayStore {
        id: birthdayStore
        objectName: "birthdayStore"
        familyColor: Plasmoid.configuration.familyColor || "#00E5FF"
        friendColor: Plasmoid.configuration.friendColor || "#8055D9"
        otherColor: Plasmoid.configuration.otherColor || "#2ED573"
    }

    compactRepresentation: CompactRepresentation {
        store: birthdayStore
        onToggleRequested: root.expanded = !root.expanded
    }

    fullRepresentation: FullRepresentation {
        store: birthdayStore
        fontSizeMode: Plasmoid.configuration.fontSizeMode || "medium"
        cellScalePercent: Plasmoid.configuration.cellScalePercent || 100
        weekStartsMonday: Plasmoid.configuration.weekStartsMonday !== undefined
            ? Plasmoid.configuration.weekStartsMonday : true
        showYearInHeader: Plasmoid.configuration.showYearInHeader !== undefined
            ? Plasmoid.configuration.showYearInHeader : true
        cardOpacity: Plasmoid.configuration.cardOpacity !== undefined
            ? Plasmoid.configuration.cardOpacity : 92
    }

    Component.onCompleted: {
        if (Plasmoid.configuration.notificationsEnabled !== false) {
            birthdayStore.notifyTodayBirthdays()
        }
    }
}
