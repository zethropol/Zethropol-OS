import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: fullRoot

    required property var controller
    property int cardOpacity: 92

    readonly property real effectiveOpacity: Math.max(0.15, Math.min(1.0, cardOpacity / 100.0))

    readonly property bool showCard: Boolean(controller && controller.cardVisible)

    // Theme-aware Plasma 6 palette (adapts automatically to Neon Navy, Amber Night, Slate Mist)
    readonly property color bgBase: Kirigami.Theme.backgroundColor
    readonly property color bgSurface: Kirigami.Theme.alternateBackgroundColor
    readonly property color accentColor: Kirigami.Theme.highlightColor
    readonly property color textMain: Kirigami.Theme.textColor
    readonly property color textMuted: Kirigami.Theme.disabledTextColor

    // Collapses cleanly when read so it occupies zero desktop space and intercepts no clicks
    visible: showCard
    enabled: showCard
    opacity: showCard ? 1.0 : 0.0
    implicitWidth: showCard ? 360 : 0
    implicitHeight: showCard ? (cardCol.implicitHeight + 28) : 0
    Layout.minimumWidth: showCard ? 260 : 0
    Layout.preferredWidth: showCard ? 360 : 0
    Layout.minimumHeight: showCard ? (cardCol.implicitHeight + 28) : 0
    Layout.preferredHeight: showCard ? (cardCol.implicitHeight + 28) : 0

    Rectangle {
        id: chromeCard
        objectName: "dailyInfoCard"
        anchors.fill: parent
        radius: 16
        color: Qt.rgba(fullRoot.bgBase.r, fullRoot.bgBase.g, fullRoot.bgBase.b, fullRoot.effectiveOpacity)
        border.width: 1
        border.color: Qt.rgba(fullRoot.accentColor.r, fullRoot.accentColor.g, fullRoot.accentColor.b, Math.max(0.32, fullRoot.effectiveOpacity * 0.45))
        clip: true
        layer.enabled: true
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowBlur: 0.70
            shadowVerticalOffset: 4
            shadowColor: Qt.rgba(fullRoot.accentColor.r, fullRoot.accentColor.g, fullRoot.accentColor.b, 0.28)
        }

        // Theme-driven atmospheric depth
        Rectangle {
            anchors.fill: parent
            radius: chromeCard.radius
            opacity: fullRoot.effectiveOpacity
            gradient: Gradient {
                GradientStop { position: 0.0; color: fullRoot.bgSurface }
                GradientStop { position: 0.6; color: fullRoot.bgBase }
                GradientStop { position: 1.0; color: Qt.darker(fullRoot.bgBase, 1.12) }
            }
        }

        ColumnLayout {
            id: cardCol
            anchors {
                top: parent.top
                left: parent.left
                right: parent.right
                margins: 14
            }
            spacing: 8

            // Header: Identity + Category Badge
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Controls.Label {
                    text: "ZETHROPOL GÜNLÜK BİLGİ"
                    color: fullRoot.textMuted
                    font.pixelSize: 10
                    font.bold: true
                    font.letterSpacing: 1.0
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }

                Rectangle {
                    radius: 7
                    color: {
                        var cid = fullRoot.controller ? fullRoot.controller.categoryId : ""
                        if (cid === "astronomy") return Qt.rgba(128 / 255, 85 / 255, 217 / 255, 0.28)
                        if (cid === "history") return Qt.rgba(41 / 255, 121 / 255, 255 / 255, 0.28)
                        return Qt.rgba(fullRoot.accentColor.r, fullRoot.accentColor.g, fullRoot.accentColor.b, 0.22)
                    }
                    border.width: 1
                    border.color: {
                        var cid = fullRoot.controller ? fullRoot.controller.categoryId : ""
                        if (cid === "astronomy") return "#8055D9"
                        if (cid === "history") return "#2979FF"
                        return fullRoot.accentColor
                    }
                    implicitWidth: catLabel.implicitWidth + 12
                    implicitHeight: 20

                    Controls.Label {
                        id: catLabel
                        objectName: "categoryLabel"
                        anchors.centerIn: parent
                        text: fullRoot.controller ? fullRoot.controller.categoryLabel : ""
                        color: fullRoot.textMain
                        font.pixelSize: 10
                        font.bold: true
                    }
                }
            }

            // Fact Title
            Controls.Label {
                objectName: "factTitleLabel"
                Layout.fillWidth: true
                text: fullRoot.controller ? fullRoot.controller.title : ""
                color: fullRoot.textMain
                font.pixelSize: 15
                font.bold: true
                wrapMode: Text.WordWrap
            }

            // Single Concise Fact Body
            Controls.Label {
                objectName: "factBodyLabel"
                Layout.fillWidth: true
                text: fullRoot.controller ? fullRoot.controller.body : ""
                color: Qt.rgba(fullRoot.textMain.r, fullRoot.textMain.g, fullRoot.textMain.b, 0.88)
                font.pixelSize: 12
                lineHeight: 1.3
                wrapMode: Text.WordWrap
            }

            // Footer: Source + "Okudum" Button
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Controls.Label {
                    id: sourceLbl
                    objectName: "factSourceLabel"
                    Layout.fillWidth: true
                    visible: text.length > 0
                    readonly property string url: (fullRoot.controller && fullRoot.controller.sourceUrl)
                        ? fullRoot.controller.sourceUrl : ""
                    readonly property bool hasUrl: url.indexOf("https://") === 0
                    text: (fullRoot.controller && fullRoot.controller.source)
                        ? ("Kaynak: " + fullRoot.controller.source)
                        : ""
                    color: hasUrl ? fullRoot.accentColor : fullRoot.textMuted
                    font.pixelSize: 10
                    font.underline: hasUrl && sourceMouse.containsMouse
                    elide: Text.ElideRight

                    MouseArea {
                        id: sourceMouse
                        anchors.fill: parent
                        enabled: sourceLbl.hasUrl
                        hoverEnabled: true
                        cursorShape: sourceLbl.hasUrl ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: Qt.openUrlExternally(sourceLbl.url)
                    }
                }

                Controls.Button {
                    id: readBtn
                    objectName: "markReadButton"
                    text: "Okudum"
                    implicitHeight: 28
                    leftPadding: 14
                    rightPadding: 14
                    onClicked: {
                        if (fullRoot.controller) {
                            fullRoot.controller.markAsRead()
                        }
                    }
                    contentItem: Controls.Label {
                        text: readBtn.text
                        color: Kirigami.Theme.highlightedTextColor
                        font.pixelSize: 11
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 8
                        color: readBtn.hovered ? Qt.lighter(fullRoot.accentColor, 1.15) : fullRoot.accentColor
                        border.width: 1
                        border.color: Qt.rgba(fullRoot.textMain.r, fullRoot.textMain.g, fullRoot.textMain.b, 0.35)
                    }
                }
            }
        }
    }
}
