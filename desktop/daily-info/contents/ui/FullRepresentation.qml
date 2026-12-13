import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Item {
    id: fullRoot

    required property var controller

    readonly property bool showCard: Boolean(controller && controller.cardVisible)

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

    // Fixed Orbit Chrome – Neon Navy Surface (independent of KDE system theme)
    Rectangle {
        id: chromeCard
        objectName: "dailyInfoCard"
        anchors.fill: parent
        radius: 16
        color: "#050A18"
        border.width: 1
        border.color: "#8E9FB8" // Chrome/silver edge
        clip: true

        // Subtle Neon Navy atmospheric depth
        Rectangle {
            anchors.fill: parent
            radius: chromeCard.radius
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#111D3E" }
                GradientStop { position: 0.55; color: "#0B132B" }
                GradientStop { position: 1.0; color: "#050A18" }
            }
        }

        // Top electric cyan accent line
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            height: 2
            radius: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#00E5FF" }
                GradientStop { position: 0.5; color: "#2979FF" }
                GradientStop { position: 1.0; color: "#8055D9" }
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
                    color: "#C4D4EC"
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
                        return Qt.rgba(0 / 255, 229 / 255, 255 / 255, 0.20)
                    }
                    border.width: 1
                    border.color: {
                        var cid = fullRoot.controller ? fullRoot.controller.categoryId : ""
                        if (cid === "astronomy") return "#8055D9"
                        if (cid === "history") return "#2979FF"
                        return "#00E5FF"
                    }
                    implicitWidth: catLabel.implicitWidth + 12
                    implicitHeight: 20

                    Controls.Label {
                        id: catLabel
                        objectName: "categoryLabel"
                        anchors.centerIn: parent
                        text: fullRoot.controller ? fullRoot.controller.categoryLabel : ""
                        color: "#FFFFFF"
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
                color: "#FFFFFF"
                font.pixelSize: 15
                font.bold: true
                wrapMode: Text.WordWrap
            }

            // Single Concise Fact Body
            Controls.Label {
                objectName: "factBodyLabel"
                Layout.fillWidth: true
                text: fullRoot.controller ? fullRoot.controller.body : ""
                color: "#D4E4FA"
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
                    color: hasUrl ? "#8CB8E8" : "#8E9FB8"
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
                        color: "#050A18"
                        font.pixelSize: 11
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 8
                        color: readBtn.hovered ? "#40EEFF" : "#00E5FF"
                        border.width: 1
                        border.color: "#C4D4EC"
                    }
                }
            }
        }
    }
}
