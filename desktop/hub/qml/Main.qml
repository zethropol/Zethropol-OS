import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: 1120
    height: 760
    minimumWidth: 860
    minimumHeight: 580
    title: "Zethropol Hub — Uygulama, Widget ve Tema Merkezi"
    color: OrbitTheme.bgBase

    property bool showLogDrawer: false

    // Subtle Neon Navy atmospheric radial sheen
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#09132E" }
            GradientStop { position: 0.55; color: OrbitTheme.bgBase }
            GradientStop { position: 1.0; color: "#030712" }
        }
    }

    component ChromeButton: Rectangle {
        id: btn
        property string text: ""
        property bool primary: false
        property bool enabledBtn: true
        signal clicked()

        implicitHeight: 36
        implicitWidth: Math.max(108, btnLabel.implicitWidth + 28)
        radius: OrbitTheme.radiusSm
        opacity: enabledBtn ? 1.0 : 0.45

        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: primary
                    ? (btnArea.containsMouse ? OrbitTheme.chromeHoverTop : OrbitTheme.chromeTop)
                    : (btnArea.containsMouse ? OrbitTheme.darkChromeHoverTop : OrbitTheme.darkChromeTop)
            }
            GradientStop {
                position: 1.0
                color: primary
                    ? (btnArea.containsMouse ? OrbitTheme.chromeHoverBot : OrbitTheme.chromeBot)
                    : (btnArea.containsMouse ? OrbitTheme.darkChromeHoverBot : OrbitTheme.darkChromeBot)
            }
        }
        border.width: 1
        border.color: primary
            ? (btnArea.containsMouse ? OrbitTheme.accentPrimary : "#FFFFFF")
            : (btnArea.containsMouse ? OrbitTheme.accentPrimary : OrbitTheme.borderStrong)

        Text {
            id: btnLabel
            anchors.centerIn: parent
            text: btn.text
            color: btn.primary ? OrbitTheme.textOnChrome : OrbitTheme.textPrimary
            font.pixelSize: 13
            font.weight: Font.DemiBold
        }

        MouseArea {
            id: btnArea
            anchors.fill: parent
            hoverEnabled: true
            enabled: btn.enabledBtn
            cursorShape: btn.enabledBtn ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: btn.clicked()
        }
    }

    component CategoryTab: Rectangle {
        id: tab
        property string key: ""
        property string label: ""
        property int count: 0
        readonly property bool active: hubModel.activeCategory === key

        implicitHeight: 40
        implicitWidth: tabRow.implicitWidth + 32
        radius: OrbitTheme.radiusMd
        color: active ? OrbitTheme.bgSurfaceSecondary : (tabArea.containsMouse ? OrbitTheme.bgSurface : "transparent")
        border.width: 1
        border.color: active ? OrbitTheme.accentPrimary : (tabArea.containsMouse ? OrbitTheme.borderStrong : OrbitTheme.borderSubtle)

        RowLayout {
            id: tabRow
            anchors.centerIn: parent
            spacing: 8

            Text {
                text: tab.label
                color: tab.active ? OrbitTheme.accentPrimary : OrbitTheme.textPrimary
                font.pixelSize: 14
                font.weight: tab.active ? Font.Bold : Font.Medium
            }

            Rectangle {
                implicitWidth: Math.max(24, countText.implicitWidth + 10)
                implicitHeight: 20
                radius: 10
                color: tab.active ? OrbitTheme.cyanGlowSubtle : OrbitTheme.bgInput
                border.width: 1
                border.color: tab.active ? OrbitTheme.accentPrimary : OrbitTheme.borderSubtle

                Text {
                    id: countText
                    anchors.centerIn: parent
                    text: tab.count
                    color: tab.active ? OrbitTheme.accentPrimary : OrbitTheme.textSecondary
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
            }
        }

        MouseArea {
            id: tabArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: hubModel.activeCategory = tab.key
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 14

        // Top Header Bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 74
            radius: OrbitTheme.radiusLg
            color: OrbitTheme.bgSurface
            border.width: 1
            border.color: OrbitTheme.borderStrong

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 14

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: "ZETHROPOL HUB"
                        color: OrbitTheme.accentPrimary
                        font.pixelSize: 19
                        font.weight: Font.Bold
                        font.letterSpacing: 1.4
                    }
                    Text {
                        text: "Orbit Chrome – Neon Navy  •  Depo: " + hubModel.repoDirectory
                        color: OrbitTheme.textSecondary
                        font.pixelSize: 11
                        elide: Text.ElideMiddle
                        Layout.maximumWidth: 480
                    }
                }

                Item { Layout.fillWidth: true }

                ChromeButton {
                    text: hubModel.updatesCount > 0
                        ? ("Tüm Güncellemeleri Kur (" + hubModel.updatesCount + ")")
                        : "Tüm Paketler Güncel"
                    primary: hubModel.updatesCount > 0
                    enabledBtn: !hubModel.busy && hubModel.updatesCount > 0
                    onClicked: hubModel.updateAllAvailable()
                }

                ChromeButton {
                    text: "Plasma'yı Yenile"
                    enabledBtn: !hubModel.busy
                    onClicked: hubModel.restartPlasma()
                }

                ChromeButton {
                    text: "Yenile"
                    enabledBtn: !hubModel.busy
                    onClicked: hubModel.refresh()
                }
            }
        }

        // Category Tabs + Search + Status Filters
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            CategoryTab { key: "apps";    label: "Uygulamalar"; count: hubModel.appsCount }
            CategoryTab { key: "widgets"; label: "Widget'lar";  count: hubModel.widgetsCount }
            CategoryTab { key: "themes";  label: "Temalar";     count: hubModel.themesCount }

            Item { Layout.fillWidth: true }

            Rectangle {
                implicitWidth: 260
                implicitHeight: 40
                radius: OrbitTheme.radiusMd
                color: OrbitTheme.bgInput
                border.width: 1
                border.color: searchField.activeFocus ? OrbitTheme.borderFocus : OrbitTheme.borderSubtle

                TextInput {
                    id: searchField
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    verticalAlignment: TextInput.AlignVCenter
                    color: OrbitTheme.textPrimary
                    font.pixelSize: 13
                    selectionColor: OrbitTheme.accentCobalt
                    onTextChanged: hubModel.searchQuery = text

                    Text {
                        anchors.fill: parent
                        verticalAlignment: Text.AlignVCenter
                        text: "Uygulama, widget veya tema ara..."
                        color: OrbitTheme.textMuted
                        font.pixelSize: 13
                        visible: searchField.text.length === 0
                    }
                }
            }
        }

        // Package Grid / List
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: OrbitTheme.radiusLg
            color: OrbitTheme.bgSurface
            border.width: 1
            border.color: OrbitTheme.borderSubtle
            clip: true

            GridView {
                id: pkgGrid
                anchors.fill: parent
                anchors.margins: 14
                cellWidth: Math.max(320, Math.floor((width - 8) / Math.max(1, Math.floor(width / 340))))
                cellHeight: 142
                model: hubModel
                clip: true

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: Item {
                    width: pkgGrid.cellWidth
                    height: pkgGrid.cellHeight

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 6
                        radius: OrbitTheme.radiusMd
                        color: cardArea.containsMouse ? OrbitTheme.bgSurfaceHover : OrbitTheme.bgSurfaceSecondary
                        border.width: 1
                        border.color: stateKey === "update_available"
                            ? OrbitTheme.accentPrimary
                            : (cardArea.containsMouse ? OrbitTheme.borderStrong : OrbitTheme.borderSubtle)

                        MouseArea {
                            id: cardArea
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Text {
                                    text: displayName
                                    color: OrbitTheme.textPrimary
                                    font.pixelSize: 15
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                Rectangle {
                                    implicitHeight: 22
                                    implicitWidth: badgeText.implicitWidth + 14
                                    radius: 11
                                    color: stateKey === "update_available"
                                        ? Qt.rgba(0.0, 0.898, 1.0, 0.18)
                                        : (stateKey === "up_to_date" ? Qt.rgba(0.0, 0.902, 0.463, 0.16) : OrbitTheme.bgInput)
                                    border.width: 1
                                    border.color: stateKey === "update_available"
                                        ? OrbitTheme.accentPrimary
                                        : (stateKey === "up_to_date" ? OrbitTheme.success : OrbitTheme.borderSubtle)

                                    Text {
                                        id: badgeText
                                        anchors.centerIn: parent
                                        text: stateKey === "update_available"
                                            ? "Güncelleme Var"
                                            : (stateKey === "up_to_date" ? "Güncel" : "Kurulu Değil")
                                        color: stateKey === "update_available"
                                            ? OrbitTheme.accentPrimary
                                            : (stateKey === "up_to_date" ? OrbitTheme.success : OrbitTheme.textSecondary)
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                    }
                                }
                            }

                            Text {
                                text: description
                                color: OrbitTheme.textSecondary
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Item { Layout.fillHeight: true }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Text {
                                    text: stateKey === "update_available"
                                        ? ("v" + installedVersion + "  →  v" + repoVersion)
                                        : (installedVersion.length > 0 ? ("v" + installedVersion) : ("Depo: v" + repoVersion))
                                    color: stateKey === "update_available" ? OrbitTheme.warning : OrbitTheme.textMuted
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }

                                ChromeButton {
                                    implicitHeight: 30
                                    implicitWidth: 96
                                    text: stateKey === "update_available"
                                        ? "Güncelle"
                                        : (stateKey === "up_to_date" ? "Yeniden Kur" : "Kur")
                                    primary: stateKey !== "up_to_date"
                                    enabledBtn: !hubModel.busy && canInstallOrUpdate
                                    onClicked: {
                                        root.showLogDrawer = true
                                        hubModel.installOrUpdatePackage(pkgName)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: pkgGrid.count === 0
                text: "Bu kategoride eşleşen paket bulunamadı."
                color: OrbitTheme.textMuted
                font.pixelSize: 14
            }
        }

        // Collapsible Live Terminal Log Drawer
        Rectangle {
            Layout.fillWidth: true
            visible: root.showLogDrawer
            implicitHeight: 150
            radius: OrbitTheme.radiusMd
            color: OrbitTheme.bgInput
            border.width: 1
            border.color: OrbitTheme.borderStrong

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "Kurulum Günlüğü"
                        color: OrbitTheme.accentPrimary
                        font.pixelSize: 12
                        font.weight: Font.Bold
                    }
                    Item { Layout.fillWidth: true }
                    ChromeButton {
                        implicitHeight: 24
                        implicitWidth: 74
                        text: "Temizle"
                        onClicked: hubModel.clearLog()
                    }
                }

                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true

                    TextArea {
                        readOnly: true
                        text: hubModel.logOutput
                        color: OrbitTheme.textPrimary
                        font.family: "monospace"
                        font.pixelSize: 11
                        background: null
                        wrapMode: TextEdit.Wrap
                    }
                }
            }
        }

        // Bottom Status Bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Rectangle {
                width: 9
                height: 9
                radius: 5
                color: hubModel.busy ? OrbitTheme.warning : OrbitTheme.success
            }

            Text {
                text: hubModel.statusMessage
                color: OrbitTheme.textSecondary
                font.pixelSize: 12
                Layout.fillWidth: true
                elide: Text.ElideRight
            }

            ChromeButton {
                implicitHeight: 28
                implicitWidth: 118
                text: root.showLogDrawer ? "Günlüğü Gizle" : "Günlüğü Göster"
                onClicked: root.showLogDrawer = !root.showLogDrawer
            }
        }
    }
}
