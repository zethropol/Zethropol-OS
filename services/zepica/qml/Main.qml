import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "zepicaMainWindow"

    visible: true
    width: 1120
    height: 760
    minimumWidth: 820
    minimumHeight: 580
    title: "Zethropol ZEPICA — Görsel Üretim Stüdyosu"
    color: ZepicaTheme.bgBase

    property int activeTab: 0 // 0: Studio, 1: Model Hub, 2: Library, 3: Edit

    RowLayout {
        anchors.fill: parent
        anchors.margins: ZepicaTheme.spacingMd
        spacing: ZepicaTheme.spacingMd

        // Left Navigation Rail
        Rectangle {
            Layout.preferredWidth: root.width < 920 ? 116 : 156
            Layout.fillHeight: true
            radius: ZepicaTheme.radiusLg
            color: ZepicaTheme.bgSurface
            border.width: 1
            border.color: ZepicaTheme.borderSubtle

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: ZepicaTheme.spacingMd
                spacing: ZepicaTheme.spacingSm

                RowLayout {
                    Layout.fillWidth: true
                    spacing: ZepicaTheme.spacingSm

                    Rectangle {
                        width: 32
                        height: 32
                        radius: ZepicaTheme.radiusSm
                        color: ZepicaTheme.bgBase
                        border.width: 1
                        border.color: ZepicaTheme.borderStrong
                        clip: true

                        Image {
                            anchors.fill: parent
                            anchors.margins: 2
                            source: "qrc:/icons/zethropol-zepica-256.png"
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            mipmap: true
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: "ZEPICA"
                        textFormat: Text.PlainText
                        color: ZepicaTheme.textPrimary
                        font.pixelSize: 15
                        font.bold: true
                        elide: Text.ElideRight
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: ZepicaTheme.borderSubtle
                }

                ZethropolButton {
                    objectName: "navStudioButton"
                    Layout.fillWidth: true
                    text: "Studio"
                    checkable: true
                    checked: root.activeTab === 0
                    onClicked: root.activeTab = 0
                }

                ZethropolButton {
                    objectName: "navModelHubButton"
                    Layout.fillWidth: true
                    text: "Model Hub"
                    checkable: true
                    checked: root.activeTab === 1
                    onClicked: root.activeTab = 1
                }

                ZethropolButton {
                    objectName: "navLibraryButton"
                    Layout.fillWidth: true
                    text: "Library"
                    checkable: true
                    checked: root.activeTab === 2
                    onClicked: root.activeTab = 2
                }

                ZethropolButton {
                    objectName: "navEditButton"
                    Layout.fillWidth: true
                    text: "Edit"
                    checkable: true
                    checked: root.activeTab === 3
                    onClicked: root.activeTab = 3
                }

                Item { Layout.fillHeight: true }

                Text {
                    Layout.fillWidth: true
                    text: "Zethropol Core Intelligence"
                    textFormat: Text.PlainText
                    color: ZepicaTheme.textMuted
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                }
            }
        }

        // Main Screen Stack (preserves StudioView state across tab switches)
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.activeTab

            StudioView {
                id: studioView
                onOpenModelHubRequested: root.activeTab = 1
                onOpenInDesignerRequested: function(imagePath) {
                    if (imagePath && imagePath.length > 0) {
                        ZepicaBridge.designer.loadBaseLayer(imagePath)
                    }
                    root.activeTab = 3
                }
            }

            ModelHubView {
                id: modelHubView
            }

            LibraryView {
                id: libraryView
            }

            EditView {
                id: editView
            }
        }
    }
}
