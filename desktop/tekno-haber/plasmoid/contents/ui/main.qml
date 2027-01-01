import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.zethropol.teknohaber 1.0

PlasmoidItem {
    id: root
    implicitWidth: 380
    implicitHeight: 420
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation
    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    readonly property int cardOpacity: Plasmoid.configuration.cardOpacity !== undefined
        ? Plasmoid.configuration.cardOpacity : 92
    readonly property real effectiveOpacity: Math.max(0.15, Math.min(1.0, cardOpacity / 100.0))
    readonly property int refreshMinutes: Plasmoid.configuration.refreshMinutes !== undefined
        ? Math.max(10, Math.min(120, Plasmoid.configuration.refreshMinutes)) : 30

    readonly property color themeBg: Kirigami.Theme.backgroundColor
    readonly property color themeAltBg: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeText: Kirigami.Theme.textColor
    readonly property color themeSubtext: Kirigami.Theme.disabledTextColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeBorder: Qt.rgba(themeAccent.r, themeAccent.g, themeAccent.b, 0.32)
    readonly property color themeShadow: Qt.rgba(themeAccent.r, themeAccent.g, themeAccent.b, 0.28)

    NewsModel {
        id: widgetNewsModel
        widgetMode: true
    }

    Timer {
        interval: root.refreshMinutes * 60 * 1000
        running: true
        repeat: true
        onTriggered: widgetNewsModel.refresh()
    }

    fullRepresentation: Rectangle {
        id: container
        implicitWidth: 380
        implicitHeight: 420
        radius: 14
        color: Qt.rgba(root.themeBg.r, root.themeBg.g, root.themeBg.b, root.effectiveOpacity)
        border.width: 1
        border.color: Qt.rgba(root.themeBorder.r, root.themeBorder.g, root.themeBorder.b, Math.max(0.45, root.effectiveOpacity))

        Rectangle {
            id: containerShadowSrc
            anchors.fill: parent
            radius: parent.radius
            color: container.color
            visible: false
        }
        MultiEffect {
            anchors.fill: parent
            source: containerShadowSrc
            z: -1
            visible: root.effectiveOpacity > 0.2
            shadowEnabled: true
            shadowBlur: 0.7
            shadowVerticalOffset: 4
            shadowColor: root.themeShadow
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            // Header
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    text: "TEKNO HABER"
                    color: root.themeAccent
                    font.pixelSize: 13
                    font.weight: Font.Bold
                    font.letterSpacing: 1.2
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }

                Text {
                    text: widgetNewsModel.systemLanguageLabel
                    color: root.themeSubtext
                    font.pixelSize: 10
                }

                Rectangle {
                    implicitWidth: 62
                    implicitHeight: 24
                    radius: 6
                    color: root.themeAltBg
                    border.width: 1
                    border.color: refreshMouse.containsMouse ? root.themeAccent : root.themeBorder

                    Text {
                        anchors.centerIn: parent
                        text: widgetNewsModel.loading ? "..." : "Yenile"
                        color: root.themeText
                        font.pixelSize: 11
                    }
                    MouseArea {
                        id: refreshMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: widgetNewsModel.refresh()
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: root.themeBorder
            }

            // News Cards (Title + 1-2 line summary; click opens in Zethropol Tekno Haber app)
            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 8
                model: widgetNewsModel
                clip: true

                delegate: Rectangle {
                    width: list.width
                    height: itemCol.implicitHeight + 16
                    radius: 10
                    color: cardMouse.containsMouse
                        ? Qt.tint(root.themeAltBg, Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.14))
                        : root.themeAltBg
                    border.width: 1
                    border.color: cardMouse.containsMouse ? root.themeAccent : root.themeBorder

                    ColumnLayout {
                        id: itemCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 8
                        spacing: 4

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: sourceName + " • " + category
                                color: root.themeAccent
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Text {
                                text: publishedText
                                color: root.themeSubtext
                                font.pixelSize: 10
                            }
                        }

                        Text {
                            text: displayTitle
                            color: root.themeText
                            font.pixelSize: 12
                            font.weight: Font.Bold
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        Text {
                            text: displaySummary
                            color: root.themeSubtext
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    MouseArea {
                        id: cardMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: widgetNewsModel.openArticleInApp(articleId)
                    }
                }

                Text {
                    anchors.centerIn: parent
                    visible: list.count === 0
                    width: parent.width - 20
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: widgetNewsModel.statusMessage.length > 0
                        ? widgetNewsModel.statusMessage
                        : (widgetNewsModel.loading ? "Haberler yükleniyor..." : "Haber bulunamadı. Yenile butonuna tıklayın.")
                    color: root.themeSubtext
                    font.pixelSize: 11
                }
            }
        }
    }
}
