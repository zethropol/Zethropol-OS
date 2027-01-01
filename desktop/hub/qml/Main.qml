import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: 1120
    height: 760
    minimumWidth: 860
    minimumHeight: 580
    title: "Zethropol Hub v0.2.0 — Uygulama, Widget ve Tema Merkezi"
    color: OrbitTheme.bgBase

    property bool showLogDrawer: false
    property string pendingRemovePkg: ""
    property string pendingRemoveTitle: ""

    // Dynamic themed gradient backdrop
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: OrbitTheme.gradTop }
            GradientStop { position: 0.5; color: OrbitTheme.gradMid }
            GradientStop { position: 1.0; color: OrbitTheme.gradBot }
        }
    }

    Dialog {
        id: confirmRemoveDialog
        modal: true
        anchors.centerIn: parent
        width: 400
        title: "Paketi Kaldır"
        standardButtons: Dialog.Yes | Dialog.No
        Text {
            width: parent.width
            text: "\"" + root.pendingRemoveTitle + "\" (" + root.pendingRemovePkg + ") paketini sistemden kaldırmak istediğinize emin misiniz?"
            color: OrbitTheme.textPrimary
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (root.pendingRemovePkg.length > 0) {
                root.showLogDrawer = true
                hubModel.removePackage(root.pendingRemovePkg)
                root.pendingRemovePkg = ""
                root.pendingRemoveTitle = ""
            }
        }
    }

    component ChromeButton: Item {
        id: btn
        property string text: ""
        property bool primary: false
        property bool enabledBtn: true
        signal clicked()

        implicitHeight: 34
        implicitWidth: Math.max(78, btnLabel.implicitWidth + 22)
        opacity: enabledBtn ? 1.0 : 0.45

        Rectangle {
            id: btnBg
            anchors.fill: parent
            radius: OrbitTheme.radiusMd
            gradient: Gradient {
                GradientStop {
                    position: 0.0
                    color: btn.primary
                        ? (btnArea.containsMouse ? OrbitTheme.chromeHoverTop : OrbitTheme.chromeTop)
                        : (btnArea.containsMouse ? OrbitTheme.darkChromeHoverTop : OrbitTheme.darkChromeTop)
                }
                GradientStop {
                    position: 1.0
                    color: btn.primary
                        ? (btnArea.containsMouse ? OrbitTheme.chromeHoverBot : OrbitTheme.chromeBot)
                        : (btnArea.containsMouse ? OrbitTheme.darkChromeHoverBot : OrbitTheme.darkChromeBot)
                }
            }
            border.width: 1
            border.color: btn.primary
                ? (btnArea.containsMouse ? "#7DD3FC" : OrbitTheme.accentPrimary)
                : (btnArea.containsMouse ? OrbitTheme.accentPrimary : OrbitTheme.borderStrong)
        }

        MultiEffect {
            visible: btn.primary || btnArea.containsMouse
            source: btnBg
            anchors.fill: btnBg
            z: -1
            shadowEnabled: true
            shadowColor: OrbitTheme.neonShadow
            shadowBlur: 0.65
            shadowVerticalOffset: 3
            shadowHorizontalOffset: 0
        }

        Text {
            id: btnLabel
            anchors.centerIn: parent
            text: btn.text
            color: btn.primary ? "#FFFFFF" : OrbitTheme.textPrimary
            font.pixelSize: 12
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

    component CategoryTab: Item {
        id: tab
        property string key: ""
        property string label: ""
        property int count: 0
        readonly property bool active: hubModel.activeCategory === key

        implicitHeight: 40
        implicitWidth: tabRow.implicitWidth + 32

        Rectangle {
            id: tabBg
            anchors.fill: parent
            radius: OrbitTheme.radiusMd
            color: tab.active ? "#152748" : (tabArea.containsMouse ? OrbitTheme.bgSurface : "#091121")
            border.width: 1
            border.color: tab.active ? OrbitTheme.accentPrimary : (tabArea.containsMouse ? OrbitTheme.borderStrong : OrbitTheme.borderSubtle)
        }

        MultiEffect {
            visible: tab.active
            source: tabBg
            anchors.fill: tabBg
            z: -1
            shadowEnabled: true
            shadowColor: OrbitTheme.neonShadow
            shadowBlur: 0.65
            shadowVerticalOffset: 3
            shadowHorizontalOffset: 0
        }

        RowLayout {
            id: tabRow
            anchors.centerIn: parent
            spacing: 8

            Text {
                text: tab.label
                color: tab.active ? "#F8FAFC" : OrbitTheme.textSecondary
                font.pixelSize: 13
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

        // Top Header Bar with Neon Drop-Shadow
        Item {
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight + 24

            Rectangle {
                id: headerBg
                anchors.fill: parent
                radius: OrbitTheme.radiusLg
                color: OrbitTheme.bgSurface
                border.width: 1
                border.color: OrbitTheme.borderStrong
            }

            MultiEffect {
                source: headerBg
                anchors.fill: headerBg
                z: -1
                shadowEnabled: true
                shadowColor: OrbitTheme.neonShadow
                shadowBlur: 0.75
                shadowVerticalOffset: 5
                shadowHorizontalOffset: 0
            }

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 2
                        RowLayout {
                            spacing: 8
                            Text {
                                text: "ZETHROPOL HUB"
                                color: OrbitTheme.accentPrimary
                                font.pixelSize: 18
                                font.weight: Font.Bold
                                font.letterSpacing: 1.3
                            }
                            Rectangle {
                                radius: 10
                                color: OrbitTheme.cyanGlowSubtle
                                border.color: OrbitTheme.accentPrimary
                                implicitHeight: 20
                                implicitWidth: hubVerLbl.implicitWidth + 14
                                Text {
                                    id: hubVerLbl
                                    anchors.centerIn: parent
                                    text: "v0.2.0"
                                    color: OrbitTheme.accentPrimaryHover
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }
                        }
                        Text {
                            text: "Uygulama, Widget ve Tema Merkezi  •  Depo: " + hubModel.repoDirectory
                            color: OrbitTheme.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                        }
                    }

                    ComboBox {
                        id: hubThemeCombo
                        model: ["Neon Navy", "Amber Night", "Slate Mist"]
                        currentIndex: Math.max(0, model.indexOf(OrbitTheme.themeName))
                        implicitWidth: 124
                        implicitHeight: 32
                        font.pixelSize: 11
                        onActivated: OrbitTheme.themeName = currentText
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8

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

        // Package Grid / List with Neon Drop-Shadow
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Rectangle {
                id: gridPanelBg
                anchors.fill: parent
                radius: OrbitTheme.radiusLg
                color: OrbitTheme.bgSurface
                border.width: 1
                border.color: OrbitTheme.borderSubtle
            }

            MultiEffect {
                source: gridPanelBg
                anchors.fill: gridPanelBg
                z: -1
                shadowEnabled: true
                shadowColor: "#4238BDF8"
                shadowBlur: 0.75
                shadowVerticalOffset: 5
                shadowHorizontalOffset: 0
            }

            GridView {
                id: pkgGrid
                anchors.fill: parent
                anchors.margins: 14
                cellWidth: Math.max(320, Math.floor((width - 8) / Math.max(1, Math.floor(width / 340))))
                cellHeight: 148
                model: hubModel
                clip: true

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: Item {
                    width: pkgGrid.cellWidth
                    height: pkgGrid.cellHeight

                    Item {
                        anchors.fill: parent
                        anchors.margins: 7

                        Rectangle {
                            id: pkgCardBg
                            anchors.fill: parent
                            radius: OrbitTheme.radiusMd
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: cardArea.containsMouse ? OrbitTheme.bgSurfaceHover : OrbitTheme.bgSurfaceSecondary }
                                GradientStop { position: 1.0; color: "#0B152A" }
                            }
                            border.width: 1
                            border.color: stateKey === "update_available"
                                ? OrbitTheme.accentPrimary
                                : (cardArea.containsMouse ? "#6638BDF8" : OrbitTheme.borderSubtle)
                        }

                        MultiEffect {
                            source: pkgCardBg
                            anchors.fill: pkgCardBg
                            z: -1
                            shadowEnabled: true
                            shadowColor: stateKey === "update_available" ? "#5538BDF8" : (cardArea.containsMouse ? "#4538BDF8" : "#2838BDF8")
                            shadowBlur: 0.65
                            shadowVerticalOffset: 4
                            shadowHorizontalOffset: 0
                        }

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
                                    visible: installedVersion.length > 0 && categoryKey === "apps"
                                    implicitHeight: 30
                                    implicitWidth: 62
                                    text: "Aç"
                                    enabledBtn: !hubModel.busy
                                    onClicked: hubModel.launchPackage(pkgName)
                                }

                                ChromeButton {
                                    visible: installedVersion.length > 0 && categoryKey === "themes"
                                    implicitHeight: 30
                                    implicitWidth: 102
                                    text: "Temayı Uygula"
                                    enabledBtn: !hubModel.busy
                                    onClicked: {
                                        root.showLogDrawer = true
                                        hubModel.applyThemePackage(pkgName)
                                    }
                                }

                                ChromeButton {
                                    visible: installedVersion.length > 0 && pkgName !== "zethropol-hub"
                                    implicitHeight: 30
                                    implicitWidth: 68
                                    text: "Kaldır"
                                    enabledBtn: !hubModel.busy
                                    onClicked: {
                                        root.pendingRemovePkg = pkgName
                                        root.pendingRemoveTitle = displayName
                                        confirmRemoveDialog.open()
                                    }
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
