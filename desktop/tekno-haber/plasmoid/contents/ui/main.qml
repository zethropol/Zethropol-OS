import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.zethropol.teknohaber 1.0

PlasmoidItem {
    id: root
    implicitWidth: 380
    implicitHeight: 420
    preferredRepresentation: fullRepresentation

    NewsModel {
        id: widgetNewsModel
        widgetMode: true
    }

    fullRepresentation: Rectangle {
        implicitWidth: 380
        implicitHeight: 420
        radius: 14
        color: "#0B132B"
        border.width: 1
        border.color: "#2C427A"
        clip: true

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
                    color: "#00E5FF"
                    font.pixelSize: 13
                    font.weight: Font.Bold
                    font.letterSpacing: 1.2
                    Layout.fillWidth: true
                }

                Text {
                    text: widgetNewsModel.systemLanguageLabel
                    color: "#8E9EC4"
                    font.pixelSize: 10
                }

                Rectangle {
                    implicitWidth: 62
                    implicitHeight: 24
                    radius: 6
                    color: "#1A284D"
                    border.width: 1
                    border.color: "#2C427A"

                    Text {
                        anchors.centerIn: parent
                        text: widgetNewsModel.loading ? "..." : "Yenile"
                        color: "#F0F4FF"
                        font.pixelSize: 11
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: widgetNewsModel.refresh()
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: "#1C2B52"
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
                    color: cardMouse.containsMouse ? "#182854" : "#111D3E"
                    border.width: 1
                    border.color: cardMouse.containsMouse ? "#00E5FF" : "#1C2B52"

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
                                color: "#00E5FF"
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Text {
                                text: publishedText
                                color: "#5F7199"
                                font.pixelSize: 10
                            }
                        }

                        Text {
                            text: displayTitle
                            color: "#F0F4FF"
                            font.pixelSize: 12
                            font.weight: Font.Bold
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        Text {
                            text: displaySummary
                            color: "#8E9EC4"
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
            }
        }
    }
}
