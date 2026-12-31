import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Plasma5Support

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

    // Theme-driven palette (automatically follows active Plasma 6 theme: Neon Navy, Amber Night, etc.)
    readonly property color themeBg: Kirigami.Theme.backgroundColor
    readonly property color themeCard: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeText: Kirigami.Theme.textColor
    readonly property color themeMuted: Kirigami.Theme.disabledTextColor
    readonly property color themeBorder: Qt.rgba(themeAccent.r, themeAccent.g, themeAccent.b, 0.35)
    readonly property color themeShadow: Qt.rgba(themeAccent.r, themeAccent.g, themeAccent.b, 0.32)

    readonly property int cardOpacity: Plasmoid.configuration.cardOpacity !== undefined
        ? Plasmoid.configuration.cardOpacity : 92
    readonly property real effectiveOpacity: Math.max(0.15, Math.min(1.0, cardOpacity / 100.0))
    readonly property int refreshMinutes: Plasmoid.configuration.refreshMinutes !== undefined
        ? Math.max(1, Plasmoid.configuration.refreshMinutes) : 15
    readonly property int upcomingBirthdayDays: Plasmoid.configuration.upcomingBirthdayDays !== undefined
        ? Math.max(0, Plasmoid.configuration.upcomingBirthdayDays) : 7
    readonly property bool showWeather: Plasmoid.configuration.showWeather !== undefined
        ? Plasmoid.configuration.showWeather : true
    readonly property bool showBirthdays: Plasmoid.configuration.showBirthdays !== undefined
        ? Plasmoid.configuration.showBirthdays : true
    readonly property bool showTodo: Plasmoid.configuration.showTodo !== undefined
        ? Plasmoid.configuration.showTodo : true

    property int activeTab: 0 // 0 = Brifing, 1 = Özet (Digest)
    property string todayText: Qt.formatDate(new Date(), "dd.MM.yyyy")
    property string updatedAt: ""
    property bool loading: false
    property string errorText: ""
    property var briefingItems: [{"tag": "DURUM", "text": "Brifing yükleniyor..."}]
    property var digestItems: []

    Plasma5Support.DataSource {
        id: execSource
        engine: "executable"
        connectedSources: []
        onNewData: function(sourceName, data) {
            root.loading = false
            var stdout = (data["stdout"] || "").trim()
            var stderr = (data["stderr"] || "").trim()
            var exitCode = data["exit code"] !== undefined ? data["exit code"] : 0
            if (exitCode === 0 && stdout.length > 0) {
                try {
                    var parsed = JSON.parse(stdout)
                    if (parsed.date) root.todayText = parsed.date
                    if (parsed.updatedAt) root.updatedAt = parsed.updatedAt
                    if (parsed.briefing) root.briefingItems = parsed.briefing
                    if (parsed.digest) root.digestItems = parsed.digest
                    root.errorText = ""
                } catch (e) {
                    root.errorText = "Veri ayrıştırılamadı"
                    root.briefingItems = [{"tag": "HATA", "text": "Brifing verisi okunamadı."}]
                }
            } else {
                root.errorText = stderr.length > 0 ? stderr : "Snapshot çalıştırılamadı"
                root.briefingItems = [{"tag": "HATA", "text": "Brifing güncellenemedi: " + root.errorText}]
            }
            disconnectSource(sourceName)
        }
    }

    function refresh(clearDigest) {
        root.loading = true
        var args = ["/usr/bin/zethropol-briefing-snapshot", "--upcoming-days", String(root.upcomingBirthdayDays)]
        if (!root.showWeather) args.push("--no-weather")
        if (!root.showBirthdays) args.push("--no-birthdays")
        if (!root.showTodo) args.push("--no-todo")
        if (clearDigest) args.push("--clear-digest")
        execSource.connectSource(args.join(" "))
    }

    onUpcomingBirthdayDaysChanged: refresh(false)
    onShowWeatherChanged: refresh(false)
    onShowBirthdaysChanged: refresh(false)
    onShowTodoChanged: refresh(false)

    Timer {
        interval: root.refreshMinutes * 60 * 1000
        running: true
        repeat: true
        onTriggered: root.refresh(false)
    }

    Component.onCompleted: root.refresh(false)

    compactRepresentation: MouseArea {
        implicitWidth: compactRow.implicitWidth + 12
        implicitHeight: Math.max(24, compactRow.implicitHeight)
        onClicked: root.expanded = !root.expanded

        RowLayout {
            id: compactRow
            anchors.centerIn: parent
            spacing: 6

            Kirigami.Icon {
                source: "zethropol-briefing"
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
            }

            Rectangle {
                visible: root.digestItems.length > 0
                radius: 8
                color: root.themeAccent
                implicitWidth: Math.max(18, badgeLbl.implicitWidth + 8)
                implicitHeight: 18

                Controls.Label {
                    id: badgeLbl
                    anchors.centerIn: parent
                    text: String(root.digestItems.length)
                    color: root.themeBg
                    font.pixelSize: 10
                    font.bold: true
                }
            }
        }
    }

    fullRepresentation: Item {
        implicitWidth: 360
        implicitHeight: 290
        Layout.minimumWidth: 280
        Layout.minimumHeight: 220

        Rectangle {
            id: cardBg
            anchors.fill: parent
            anchors.margins: 4
            radius: 14
            color: Qt.rgba(root.themeBg.r, root.themeBg.g, root.themeBg.b, root.effectiveOpacity)
            border.width: 1
            border.color: root.themeBorder
        }

        MultiEffect {
            source: cardBg
            anchors.fill: cardBg
            z: -1
            shadowEnabled: true
            shadowColor: root.themeShadow
            shadowBlur: 0.7
            shadowVerticalOffset: 4
            shadowHorizontalOffset: 0
        }

        ColumnLayout {
            anchors.fill: cardBg
            anchors.margins: 12
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Controls.Label {
                    text: "ZETHROPOL BRİFİNG"
                    color: root.themeAccent
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.1
                    Layout.fillWidth: true
                }

                Controls.Label {
                    text: root.updatedAt.length > 0 ? (root.todayText + " · " + root.updatedAt) : root.todayText
                    color: root.themeMuted
                    font.pixelSize: 10
                }

                Controls.ToolButton {
                    text: root.loading ? "…" : "↻"
                    enabled: !root.loading
                    onClicked: root.refresh(false)
                    contentItem: Controls.Label {
                        text: parent.text
                        color: root.themeAccent
                        font.pixelSize: 13
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.Button {
                    text: "Günlük Brifing"
                    Layout.fillWidth: true
                    onClicked: root.activeTab = 0
                    background: Rectangle {
                        radius: 8
                        color: root.activeTab === 0
                            ? Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.22)
                            : Qt.rgba(root.themeCard.r, root.themeCard.g, root.themeCard.b, 0.75)
                        border.width: 1
                        border.color: root.activeTab === 0 ? root.themeAccent : root.themeBorder
                    }
                    contentItem: Controls.Label {
                        text: parent.text
                        color: root.activeTab === 0 ? root.themeAccent : root.themeText
                        font.pixelSize: 11
                        font.bold: root.activeTab === 0
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Controls.Button {
                    text: "Özet (" + root.digestItems.length + ")"
                    Layout.fillWidth: true
                    onClicked: root.activeTab = 1
                    background: Rectangle {
                        radius: 8
                        color: root.activeTab === 1
                            ? Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.22)
                            : Qt.rgba(root.themeCard.r, root.themeCard.g, root.themeCard.b, 0.75)
                        border.width: 1
                        border.color: root.activeTab === 1 ? root.themeAccent : root.themeBorder
                    }
                    contentItem: Controls.Label {
                        text: parent.text
                        color: root.activeTab === 1 ? root.themeAccent : root.themeText
                        font.pixelSize: 11
                        font.bold: root.activeTab === 1
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                model: root.activeTab === 0
                    ? root.briefingItems
                    : (root.digestItems.length > 0
                        ? root.digestItems
                        : [{"title": "ÖZET KUYRUĞU", "body": "Bekleyen bildirim özeti yok."}])

                delegate: Rectangle {
                    width: ListView.view.width
                    height: itemCol.implicitHeight + 12
                    radius: 8
                    color: Qt.rgba(root.themeCard.r, root.themeCard.g, root.themeCard.b, 0.88)
                    border.width: 1
                    border.color: (root.activeTab === 0 && modelData.tag === "HATA")
                        ? "#FF5268"
                        : root.themeBorder

                    ColumnLayout {
                        id: itemCol
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 8 }
                        spacing: 2

                        Controls.Label {
                            text: root.activeTab === 0 ? (modelData.tag || "BİLGİ") : (modelData.title || "Bildirim")
                            color: (root.activeTab === 0 && modelData.tag === "HATA")
                                ? "#FF5268"
                                : root.themeAccent
                            font.pixelSize: 10
                            font.bold: true
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: root.activeTab === 0 ? (modelData.text || "") : (modelData.body || "")
                            color: root.themeText
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            Controls.Button {
                visible: root.activeTab === 1 && root.digestItems.length > 0
                text: "Özet Kuyruğunu Temizle"
                Layout.fillWidth: true
                onClicked: root.refresh(true)
                background: Rectangle {
                    radius: 8
                    color: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.18)
                    border.width: 1
                    border.color: root.themeAccent
                }
                contentItem: Controls.Label {
                    text: parent.text
                    color: root.themeAccent
                    font.pixelSize: 11
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
