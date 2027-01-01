import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "deviceCenterMainWindow"
    title: "Zethropol Device Center v0.2.0"
    width: 960
    height: 620
    minimumWidth: 680
    minimumHeight: 460
    visible: true

    // 0 = Neon Navy (default), 1 = Amber Night, 2 = Slate Mist
    property int themeMode: 0
    readonly property bool amberMode: themeMode === 1
    readonly property bool slateMode: themeMode === 2
    Settings {
        category: "Appearance"
        property alias themeMode: root.themeMode
    }

    readonly property color themeBgBase: slateMode ? "#2C3440" : (amberMode ? "#070606" : "#070C18")
    readonly property color themeBgMid: slateMode ? "#313A47" : (amberMode ? "#120D0B" : "#0B1326")
    readonly property color themeSurfaceTop: slateMode ? "#36404E" : (amberMode ? "#16100E" : "#0E173D")
    readonly property color themeSurfaceBot: slateMode ? "#2E3744" : (amberMode ? "#0E0A09" : "#080E29")
    readonly property color themeBorder: slateMode ? "#485466" : (amberMode ? "#55D97706" : "#4438BDF8")
    readonly property color themeAccent: slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#38BDF8")
    readonly property color themeShadow: slateMode ? "#47141A22" : (amberMode ? "#4A D97706".replace(" ", "") : "#4538BDF8")
    readonly property color themeTextMain: slateMode ? "#E2E7EE" : (amberMode ? "#E7D5C9" : "#EAF2FF")
    readonly property color themeTextMuted: slateMode ? "#A5B2C4" : (amberMode ? "#9C8577" : "#C6D8F0")

    color: themeBgBase

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.themeBgBase }
            GradientStop { position: 0.5; color: root.themeBgMid }
            GradientStop { position: 1.0; color: root.themeBgBase }
        }
    }

    property var controller: typeof deviceController !== "undefined" ? deviceController : null
    property var tray: typeof trayController !== "undefined" ? trayController : null
    property string activeWorkspace: "devices"
    readonly property var modelRef: controller ? controller.deviceModel : null
    readonly property var workspaceModel: controller ? controller.workspaceLayoutModel : null
    readonly property bool hasActiveTransfers: controller ? controller.hasActiveTransfers : false

    onClosing: (close) => {
        if (root.tray && root.tray.minimizeToTrayOnClose) {
            close.accepted = false
            root.tray.handleMainWindowCloseRequest()
            return
        }
        if (root.hasActiveTransfers) {
            close.accepted = false
            exitTransferGuardDialog.open()
            return
        }
        if (root.tray) {
            root.tray.requestFullQuit()
        }
    }
    readonly property int deviceCount: modelRef ? modelRef.count : 0
    readonly property string viewMode: workspaceModel ? workspaceModel.viewMode : "auto"
    readonly property string focusedDeviceId: controller ? controller.focusedDeviceId : ""
    readonly property bool autoPrefersDetailed: deviceCount === 1 && width >= 760 && height >= 500
    readonly property bool isExplicitCompactMode: viewMode === "compact"
    readonly property bool showDetailedView: deviceCount > 0
        && (viewMode === "detailed" || (viewMode === "auto" && autoPrefersDetailed))
    readonly property bool showCompactGrid: deviceCount > 0
        && (viewMode === "compact" || (viewMode === "auto" && !autoPrefersDetailed))

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Top horizontal navigation bar (v0.2.0 responsive wrap on narrow widths)
        Rectangle {
            objectName: "topNavBar"
            Layout.fillWidth: true
            implicitHeight: topNavFlow.implicitHeight + 16
            radius: 14
            border.width: 1
            border.color: root.themeBorder
            gradient: Gradient {
                GradientStop { position: 0.0; color: root.themeSurfaceTop }
                GradientStop { position: 1.0; color: root.themeSurfaceBot }
            }
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.70
                shadowVerticalOffset: 4
                shadowColor: root.themeShadow
            }

            Flow {
                id: topNavFlow
                objectName: "topNavFlow"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 10

                // 1. Uygulama kimliği ve cihaz bağlamı
                Row {
                    objectName: "navGroupIdentity"
                    spacing: 8

                    Text {
                        height: 32
                        verticalAlignment: Text.AlignVCenter
                        text: "Zethropol Device Center"
                        textFormat: Text.PlainText
                        color: root.themeTextMain
                        font.pixelSize: 15
                        font.bold: true
                    }

                    ComboBox {
                        id: deviceCenterThemeCombo
                        objectName: "deviceCenterThemeCombo"
                        anchors.verticalCenter: parent.verticalCenter
                        width: 122
                        height: 28
                        model: ["Neon Navy", "Amber Night", "Slate Mist"]
                        currentIndex: root.themeMode
                        onActivated: root.themeMode = currentIndex
                    }

                    Rectangle {
                        visible: root.modelRef && root.modelRef.selectedCount > 0
                        anchors.verticalCenter: parent.verticalCenter
                        color: "#122952"
                        border.color: "#00E5FF"
                        border.width: 1
                        radius: 8
                        implicitWidth: selBadgeText.implicitWidth + 12
                        implicitHeight: 22

                        Text {
                            id: selBadgeText
                            anchors.centerIn: parent
                            text: "Seçili: " + (root.modelRef ? root.modelRef.selectedCount : 0)
                            textFormat: Text.PlainText
                            color: "#00E5FF"
                            font.pixelSize: 11
                            font.bold: true
                        }
                    }
                }

                Rectangle { width: 1; height: 24; color: "#243B7A"; visible: root.width >= 900 }

                // 2. Ana navigasyon (her zaman tek yatay satır)
                Row {
                    id: navGroupSections
                    objectName: "navGroupSections"
                    spacing: root.width < 820 ? 4 : 6

                    ZethropolButton {
                        objectName: "navDevicesBtn"
                        text: "Cihazlar"
                        ToolTip.visible: hovered
                        ToolTip.text: "Cihazlar"
                        tone: root.activeWorkspace === "devices" ? "primary" : "secondary"
                        onClicked: root.activeWorkspace = "devices"
                    }

                    ZethropolButton {
                        objectName: "navInteractionBtn"
                        text: "Etkileşim"
                        ToolTip.visible: hovered
                        ToolTip.text: "Etkileşim Merkezi"
                        tone: root.activeWorkspace === "interaction" ? "primary" : "secondary"
                        onClicked: root.activeWorkspace = "interaction"
                    }

                    ZethropolButton {
                        objectName: "navTransferBtn"
                        text: "Aktarım"
                        ToolTip.visible: hovered
                        ToolTip.text: "Dosya Aktarım Merkezi"
                        enabled: root.controller !== null
                        onClicked: transferWindow.show()
                    }

                    ZethropolButton {
                        objectName: "navNotificationsBtn"
                        text: root.controller && root.controller.unreadNotificationCount > 0
                              ? ((root.width < 820 ? "Bild." : "Bildirimler") + " (" + root.controller.unreadNotificationCount + ")")
                              : (root.width < 820 ? "Bild." : "Bildirimler")
                        ToolTip.visible: hovered
                        ToolTip.text: "Bildirim Merkezi"
                        tone: root.controller && root.controller.hasCriticalNotifications ? "danger" : "secondary"
                        enabled: root.controller !== null
                        onClicked: notificationCenterDialog.open()
                    }

                    ZethropolButton {
                        objectName: "navSecurityBtn"
                        text: root.width < 820 ? "Güv." : "Güvenlik"
                        ToolTip.visible: hovered
                        ToolTip.text: "Güvenlik Merkezi"
                        tone: root.activeWorkspace === "security" ? "primary" : "secondary"
                        enabled: root.controller !== null
                        onClicked: root.activeWorkspace = "security"
                    }

                    ZethropolButton {
                        objectName: "navHistoryBtn"
                        text: "Geçmiş"
                        ToolTip.visible: hovered
                        ToolTip.text: "İşlem Geçmişi"
                        tone: root.activeWorkspace === "history" ? "primary" : "secondary"
                        enabled: root.controller !== null
                        onClicked: root.activeWorkspace = "history"
                    }

                    ZethropolButton {
                        objectName: "navSettingsBtn"
                        text: "Ayarlar"
                        ToolTip.visible: hovered
                        ToolTip.text: "Ayarlar"
                        tone: root.activeWorkspace === "settings" ? "primary" : "secondary"
                        enabled: root.controller !== null
                        onClicked: root.activeWorkspace = "settings"
                    }
                }

                Rectangle { width: 1; height: 24; color: "#243B7A"; visible: root.width >= 900 }

                // 3. Görünüm ve çalışma alanı
                Row {
                    objectName: "navGroupWorkspace"
                    spacing: 6

                    ZethropolButton {
                        objectName: "viewModeAutoBtn"
                        text: "Otomatik"
                        tone: root.viewMode === "auto" ? "primary" : "secondary"
                        implicitHeight: 28
                        onClicked: {
                            root.activeWorkspace = "devices"
                            if (root.workspaceModel) root.workspaceModel.setViewModeFromQml("auto")
                        }
                    }

                    ZethropolButton {
                        objectName: "viewModeDetailedBtn"
                        text: "Ayrıntılı"
                        tone: root.viewMode === "detailed" ? "primary" : "secondary"
                        implicitHeight: 28
                        onClicked: {
                            root.activeWorkspace = "devices"
                            if (root.workspaceModel) root.workspaceModel.setViewModeFromQml("detailed")
                        }
                    }

                    ZethropolButton {
                        objectName: "viewModeCompactBtn"
                        text: "Kompakt"
                        tone: root.viewMode === "compact" ? "primary" : "secondary"
                        implicitHeight: 28
                        onClicked: {
                            root.activeWorkspace = "devices"
                            if (root.workspaceModel) root.workspaceModel.setViewModeFromQml("compact")
                        }
                    }

                    ZethropolButton {
                        objectName: "widgetManagerBtn"
                        text: "Widget'lar"
                        implicitHeight: 28
                        enabled: root.workspaceModel !== null
                        onClicked: widgetManagerDialog.open()
                    }
                }

                Rectangle { width: 1; height: 24; color: "#243B7A"; visible: root.width >= 900 }

                // 4. Cihaz işlemleri (Birincil: Cihaz Ekle, İkincil: Cihazları Tara)
                Row {
                    objectName: "navGroupDeviceActions"
                    spacing: 6

                    ZethropolButton {
                        objectName: "addDeviceButton"
                        text: "+ Cihaz Ekle"
                        tone: "primary"
                        enabled: root.controller !== null
                        onClicked: pairingDialog.open()
                    }

                    ZethropolButton {
                        objectName: "scanButton"
                        text: (root.controller && root.controller.discovering) ? "Taranıyor..." : "Cihazları Tara"
                        tone: "secondary"
                        enabled: root.controller !== null && !root.controller.discovering
                        onClicked: root.controller.discoverAll()
                    }

                    ZethropolButton {
                        objectName: "openLinkKdeConnectButton"
                        text: "KDE Connect Kaydını Birleştir"
                        tone: "secondary"
                        enabled: root.controller !== null
                        onClicked: {
                            linkKdeConnectDialog.refreshCandidates()
                            linkKdeConnectDialog.open()
                        }
                    }
                }
            }
        }

        // Error banner
        Rectangle {
            objectName: "errorBanner"
            Layout.fillWidth: true
            visible: root.controller !== null && root.controller.lastError.length > 0
            implicitHeight: errText.implicitHeight + 16
            radius: 10
            color: "#24112B"
            border.width: 1
            border.color: "#8055D9"

            RowLayout {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 8

                Text {
                    id: errText
                    Layout.fillWidth: true
                    text: root.controller ? root.controller.lastError : ""
                    textFormat: Text.PlainText
                    color: "#EAF2FF"
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                }

                ZethropolButton {
                    text: "Kapat"
                    implicitHeight: 26
                    onClicked: if (root.controller) root.controller.clearError()
                }
            }
        }

        // Main adaptive content area (Devices workspace)
        Rectangle {
            objectName: "devicesWorkspaceContainer"
            visible: root.activeWorkspace === "devices"
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: "#080E29"
            border.width: 1
            border.color: "#2A448A"
            clip: true

            // Empty state
            ColumnLayout {
                objectName: "emptyStateView"
                anchors.centerIn: parent
                visible: root.deviceCount === 0
                spacing: 10

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Kayıtlı cihaz bulunamadı"
                    textFormat: Text.PlainText
                    color: "#EAF2FF"
                    font.pixelSize: 16
                    font.bold: true
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "KDE Connect, Tailscale veya ADB üzerinden cihazları tarayın."
                    textFormat: Text.PlainText
                    color: "#C6D8F0"
                    font.pixelSize: 12
                }
            }

            // Single-device large detailed view
            Item {
                objectName: "singleDeviceView"
                anchors.fill: parent
                visible: root.showDetailedView

                Repeater {
                    model: root.showDetailedView ? root.modelRef : 0
                    delegate: Item {
                        id: singleView
                        required property int index
                        required property string deviceId
                        readonly property var telemetry: root.controller ? root.controller.deviceTelemetry(deviceId) : ({})
                        visible: root.focusedDeviceId.length > 0 ? (deviceId === root.focusedDeviceId) : (index === 0)
                    required property string displayName
                    required property string deviceType
                    required property string preferredTransport
                    required property string connectionState
                    required property bool isOnline
                    required property string connectionsSummary
                    required property bool permNotifications
                    required property bool permFileTransfer
                    required property string trustState
                    required property string connectionQuality
                    required property string lastError
                    required property string lastSeen

                    anchors.fill: parent

                    Flickable {
                        anchors.fill: parent
                        contentWidth: width
                        contentHeight: singleDetailCol.implicitHeight + 48
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        ColumnLayout {
                            id: singleDetailCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: root.width < 820 ? 14 : 24
                            spacing: 14

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 16

                                Device3DViewport {
                                    Layout.preferredWidth: root.width >= 960 ? 144 : 112
                                    Layout.preferredHeight: root.width >= 960 ? 144 : 112
                                    deviceType: singleView.deviceType
                                    isOnline: singleView.isOnline
                                    active: root.showDetailedView && singleView.visible && root.visibility !== Window.Minimized
                                    quick3dEnabled: root.controller ? root.controller.quick3dAvailable : false
                                }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                Text {
                                    objectName: "singleDeviceName"
                                    text: singleView.displayName
                                    textFormat: Text.PlainText
                                    color: "#EAF2FF"
                                    font.pixelSize: 22
                                    font.bold: true
                                }

                                Text {
                                    text: "Kimlik: " + singleView.deviceId.slice(0, 8) + "… • Tür: " + singleView.deviceType
                                          + " • Model: " + (singleView.telemetry.model || "Desteklenmiyor")
                                          + " • İS: " + (singleView.telemetry.os || "Desteklenmiyor")
                                    textFormat: Text.PlainText
                                    color: "#C6D8F0"
                                    font.pixelSize: 11
                                }

                                Text {
                                    text: "Durum: " + singleView.connectionState
                                          + " • Güven: " + singleView.trustState
                                          + " • Seçili Taşıma: " + singleView.preferredTransport
                                    textFormat: Text.PlainText
                                    color: singleView.isOnline ? "#00E5FF" : "#C6D8F0"
                                    font.pixelSize: 12
                                    font.bold: true
                                }

                                Text {
                                    text: "Bağlantılar: " + singleView.connectionsSummary
                                          + " • Kalite: " + singleView.connectionQuality
                                          + " • Son Görülme: " + singleView.lastSeen
                                    textFormat: Text.PlainText
                                    color: "#C6D8F0"
                                    font.pixelSize: 11
                                }

                                Text {
                                    text: "Pil: " + (singleView.telemetry.battery || "Bilinmiyor")
                                          + " • Depolama: " + (singleView.telemetry.storage || "Bilinmiyor")
                                          + " • Ağ: " + (singleView.telemetry.network || "Bilinmiyor")
                                          + " • Güncelleme: " + (singleView.telemetry.updatedAt || "Bilinmiyor")
                                          + (singleView.telemetry.isStale ? " [Son bilinen / çevrimdışı]" : "")
                                    textFormat: Text.PlainText
                                    color: "#9BB8DE"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }

                                Text {
                                    visible: singleView.lastError.length > 0
                                    text: "Son Hata: " + singleView.lastError
                                    textFormat: Text.PlainText
                                    color: "#FFB74D"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }

                        // Explicit transport selection (never auto-switched)
                        Flow {
                            Layout.fillWidth: true
                            spacing: 8
                            Text {
                                height: 34
                                verticalAlignment: Text.AlignVCenter
                                text: "Tercih Edilen Taşıma:"
                                textFormat: Text.PlainText
                                color: "#C6D8F0"
                                font.pixelSize: 12
                            }
                            ZethropolButton {
                                text: "KDE Connect"
                                tone: singleView.preferredTransport === "kdeconnect" ? "primary" : "secondary"
                                onClicked: if (root.controller) root.controller.setPreferredTransport(singleView.deviceId, "kdeconnect")
                            }
                            ZethropolButton {
                                text: "Tailscale"
                                tone: singleView.preferredTransport === "tailscale" ? "primary" : "secondary"
                                onClicked: if (root.controller) root.controller.setPreferredTransport(singleView.deviceId, "tailscale")
                            }
                            ZethropolButton {
                                text: "ADB"
                                tone: singleView.preferredTransport === "adb" ? "primary" : "secondary"
                                onClicked: if (root.controller) root.controller.setPreferredTransport(singleView.deviceId, "adb")
                            }
                            ZethropolButton {
                                text: "Uygulamalar"
                                onClicked: {
                                    appLibraryDialog.targetDeviceId = singleView.deviceId
                                    appLibraryDialog.open()
                                }
                            }
                            ZethropolButton {
                                text: "Depolama"
                                onClicked: {
                                    storageOverviewDialog.targetDeviceId = singleView.deviceId
                                    storageOverviewDialog.open()
                                }
                            }
                            ZethropolButton {
                                text: "Performans"
                                onClicked: {
                                    performanceDialog.targetDeviceId = singleView.deviceId
                                    performanceDialog.open()
                                }
                            }
                            ZethropolButton {
                                text: "Yeniden Adlandır"
                                onClicked: {
                                    renameDialog.targetDeviceId = singleView.deviceId
                                    renameInput.text = singleView.displayName
                                    renameDialog.open()
                                }
                            }
                            ZethropolButton {
                                text: "Yeniden Dene"
                                tone: "primary"
                                onClicked: if (root.controller) root.controller.retryConnection(singleView.deviceId)
                            }
                            ZethropolButton {
                                text: "Bağlantıyı Kes"
                                onClicked: {
                                    disconnectConfirmDialog.targetDeviceId = singleView.deviceId
                                    disconnectConfirmDialog.targetDeviceName = singleView.displayName
                                    disconnectConfirmDialog.open()
                                }
                            }
                        }

                        // Per-device capabilities (unsupported capabilities explicitly disabled)
                        Flow {
                            Layout.fillWidth: true
                            spacing: 8
                            Text {
                                height: 34
                                verticalAlignment: Text.AlignVCenter
                                text: "İzinler:"
                                textFormat: Text.PlainText
                                color: "#C6D8F0"
                                font.pixelSize: 12
                            }
                            ZethropolButton {
                                text: singleView.permNotifications ? "Bildirimler: Açık" : "Bildirimler: Kapalı"
                                tone: singleView.permNotifications ? "primary" : "secondary"
                                onClicked: {
                                    if (!root.controller) return
                                    if (singleView.permNotifications) root.controller.revokePermission(singleView.deviceId, "notifications")
                                    else root.controller.grantPermission(singleView.deviceId, "notifications")
                                }
                            }
                            ZethropolButton {
                                text: "Ekran Yansıtma (Desteklenmiyor)"
                                enabled: false
                            }
                            ZethropolButton {
                                text: "Güveni İptal Et"
                                tone: "danger"
                                enabled: root.controller !== null && singleView.trustState === "trusted"
                                onClicked: {
                                    revokeDialog.targetDeviceId = singleView.deviceId
                                    revokeDialog.targetDeviceName = singleView.displayName
                                    revokeDialog.open()
                                }
                            }
                        }
                        }
                    }
                }
                }
            }

            // Multi-device adaptive grid (distinct density for Auto vs Compact)
            GridView {
                id: multiGrid
                objectName: "multiDeviceGrid"
                anchors.fill: parent
                anchors.margins: root.isExplicitCompactMode ? 10 : 14
                visible: root.showCompactGrid
                clip: true
                model: root.showCompactGrid ? root.modelRef : null
                readonly property int minCardWidth: root.isExplicitCompactMode ? 210 : 260
                readonly property int maxColsByWidth: Math.max(1, Math.floor(width / minCardWidth))
                readonly property int adaptiveCols: Math.min(Math.max(1, root.deviceCount), maxColsByWidth)
                readonly property int adaptiveRows: Math.max(1, Math.ceil(Math.max(1, root.deviceCount) / adaptiveCols))
                cellWidth: Math.max(minCardWidth, Math.floor(width / adaptiveCols))
                cellHeight: root.isExplicitCompactMode
                    ? Math.max(92, Math.min(112, Math.floor(height / Math.max(3, adaptiveRows))))
                    : Math.max(132, Math.min(184, Math.floor(height / Math.max(2, adaptiveRows))))

                delegate: Item {
                    width: multiGrid.cellWidth
                    height: multiGrid.cellHeight

                    required property string deviceId
                    required property string displayName
                    required property string deviceType
                    required property string preferredTransport
                    required property string connectionState
                    required property bool isOnline
                    required property bool isSelected
                    required property string connectionsSummary

                    DeviceCard {
                        objectName: "deviceCard_" + parent.deviceId
                        anchors.fill: parent
                        anchors.margins: root.isExplicitCompactMode ? 4 : 6
                        deviceId: parent.deviceId
                        displayName: parent.displayName
                        deviceType: parent.deviceType
                        preferredTransport: parent.preferredTransport
                        connectionState: parent.connectionState
                        isOnline: parent.isOnline
                        isSelected: parent.isSelected
                        connectionsSummary: parent.connectionsSummary
                        onClicked: {
                            if (root.modelRef) root.modelRef.toggleSelection(deviceId)
                            if (root.controller) root.controller.setFocusedDeviceId(deviceId)
                        }
                    }
                }
            }
        }

        // Discovered Unmatched Endpoints panel (Stage 13.2 — never auto-adds or auto-trusts)
        Rectangle {
            objectName: "discoveredEndpointsPanel"
            visible: root.activeWorkspace === "devices"
            Layout.fillWidth: true
            implicitHeight: discCol.implicitHeight + 20
            radius: 12
            color: "#091029"
            border.color: "#1E336B"
            border.width: 1

            ColumnLayout {
                id: discCol
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: "Keşfedilen Eşleştirilmemiş Cihazlar"
                        color: "#EAF2FF"
                        font.pixelSize: 13
                        font.bold: true
                    }

                    Rectangle {
                        color: "#122952"
                        border.color: "#00E5FF"
                        border.width: 1
                        radius: 8
                        implicitWidth: discCountLbl.implicitWidth + 12
                        implicitHeight: 20
                        Label {
                            id: discCountLbl
                            anchors.centerIn: parent
                            text: root.controller ? String(root.controller.unmatchedEndpoints.length) : "0"
                            color: "#00E5FF"
                            font.pixelSize: 11
                            font.bold: true
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: root.controller
                              ? (root.controller.discovering ? "Taranıyor..." : root.controller.statusMessage)
                              : ""
                        color: "#94A3B8"
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }

                Label {
                    visible: !root.controller || root.controller.unmatchedEndpoints.length === 0
                    Layout.fillWidth: true
                    text: root.controller && root.controller.discovering
                          ? "Ağ ve bağlı aktarım yöntemleri taranıyor..."
                          : "Keşfedilmiş eşleştirilmemiş cihaz yok. 'Cihazları Tara' ile tarama başlatabilirsiniz."
                    color: "#64748B"
                    font.pixelSize: 11
                }

                Repeater {
                    objectName: "discoveredEndpointsRepeater"
                    model: root.controller ? root.controller.unmatchedEndpoints : []
                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: 40
                        radius: 8
                        color: "#0E1A3D"
                        border.color: "#243B7A"
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10

                            Label {
                                text: modelData.displayName || modelData.transportDeviceId
                                color: "#EAF2FF"
                                font.pixelSize: 12
                                font.bold: true
                            }

                            Rectangle {
                                color: "#162A56"
                                radius: 6
                                implicitWidth: trLbl.implicitWidth + 10
                                implicitHeight: 20
                                Label {
                                    id: trLbl
                                    anchors.centerIn: parent
                                    text: modelData.transport || ""
                                    color: "#38BDF8"
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                text: (modelData.endpointLabel && modelData.endpointLabel.length > 0)
                                      ? modelData.endpointLabel
                                      : modelData.transportDeviceId
                                color: "#94A3B8"
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }

                            ZethropolButton {
                                visible: modelData.transport === "kdeconnect"
                                text: "Cihazı Bağla (Onaylı)"
                                tone: "primary"
                                implicitHeight: 26
                                onClicked: {
                                    confirmLinkKdeConnectDialog.pendingTransportDeviceId = modelData.transportDeviceId || ""
                                    confirmLinkKdeConnectDialog.pendingDisplayName = modelData.displayName || modelData.transportDeviceId || ""
                                    confirmLinkKdeConnectDialog.pendingEndpointLabel = modelData.endpointLabel || ""
                                    confirmLinkKdeConnectDialog.open()
                                }
                            }

                            ZethropolButton {
                                visible: modelData.transport !== "kdeconnect"
                                text: "Eşleştirme Bilgisi"
                                tone: "secondary"
                                implicitHeight: 26
                                onClicked: pairingDialog.open()
                            }
                        }
                    }
                }
            }
        }

        // Independent Device Interaction Center workspace (Stage 10.2)
        DeviceInteractionCenter {
            id: interactionCenter
            visible: root.activeWorkspace === "interaction"
            Layout.fillWidth: true
            Layout.fillHeight: true
            controller: root.controller
            deviceModel: root.modelRef
            workspaceActive: root.activeWorkspace === "interaction"
                             && root.visible
                             && root.visibility !== Window.Minimized
            onOpenTransfersRequested: transferWindow.show()
        }

        // Security Center workspace (Stage 11.3)
        SecurityCenterView {
            id: securityCenterView
            visible: root.activeWorkspace === "security"
            Layout.fillWidth: true
            Layout.fillHeight: true
            controller: root.controller
            onOpenPairingRequested: pairingDialog.open()
        }

        // Activity History workspace (Stage 11.5)
        ActivityHistoryView {
            id: activityHistoryView
            visible: root.activeWorkspace === "history"
            Layout.fillWidth: true
            Layout.fillHeight: true
            controller: root.controller
        }

        // Central Settings workspace (Stage 12.3)
        SettingsView {
            id: settingsView
            visible: root.activeWorkspace === "settings"
            Layout.fillWidth: true
            Layout.fillHeight: true
            controller: root.controller
            tray: root.tray
            onOpenWorkspaceRequested: function(tabName) { root.activeWorkspace = tabName }
            onOpenNotificationsRequested: notificationCenterDialog.open()
        }
    }

    PairingDialog {
        id: pairingDialog
        controller: root.controller
    }

    // Explicit user confirmation for linking a KDE Connect discovered endpoint (UserConfirmed, NOT Trusted)
    Dialog {
        id: confirmLinkKdeConnectDialog
        objectName: "confirmLinkKdeConnectDialog"
        title: "KDE Connect Cihazını Bağla"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 440
        padding: 16

        property string pendingTransportDeviceId: ""
        property string pendingDisplayName: ""
        property string pendingEndpointLabel: ""

        background: Rectangle {
            color: "#0B132B"
            border.color: "#2A448A"
            border.width: 1
            radius: 12
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: confirmLinkKdeConnectDialog.pendingDisplayName
                      + " cihazını KDE Connect uç noktasıyla bağlamak istiyor musunuz?\n\n"
                      + "Not: Bu işlem yalnızca UserConfirmed kanıtı oluşturur; Zethropol Trusted güven durumu oluşturmaz."
                color: "#EAF2FF"
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                Button {
                    text: "İptal"
                    onClicked: confirmLinkKdeConnectDialog.close()
                }
                Button {
                    text: "Onayla ve Bağla"
                    onClicked: {
                        confirmLinkKdeConnectDialog.close()
                        if (root.controller) {
                            root.controller.registerDiscoveredKdeConnectDeviceConfirmed(
                                        confirmLinkKdeConnectDialog.pendingTransportDeviceId,
                                        confirmLinkKdeConnectDialog.pendingDisplayName,
                                        confirmLinkKdeConnectDialog.pendingEndpointLabel,
                                        "",
                                        true)
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: revokeDialog
        objectName: "revokeTrustDialog"
        title: "Güveni İptal Et"
        modal: true
        width: 420
        anchors.centerIn: Overlay.overlay
        property string targetDeviceId: ""
        property string targetDeviceName: ""
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Text {
            width: revokeDialog.availableWidth
            text: revokeDialog.targetDeviceName + " cihazının güven ilişkisi ve tüm izinleri iptal edilecek. Devam edilsin mi?"
            textFormat: Text.PlainText
            color: "#EAF2FF"
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (root.controller && targetDeviceId.length > 0) {
                root.controller.revokeDeviceTrust(targetDeviceId)
            }
        }
    }

    // Widget Management Panel (Visibility, Order, Z-Order, Reset with confirmation)
    Dialog {
        id: widgetManagerDialog
        objectName: "widgetManagerDialog"
        title: "Çalışma Alanı Widget Yönetimi"
        modal: true
        width: 480
        height: 360
        anchors.centerIn: Overlay.overlay
        background: Rectangle {
            radius: 14
            color: "#080E29"
            border.width: 1
            border.color: "#2A448A"
        }
        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 6
                model: root.workspaceModel
                delegate: Rectangle {
                    width: ListView.view.width
                    height: 44
                    radius: 8
                    color: "#0E173D"
                    border.width: 1
                    border.color: "#2A448A"

                    required property string widgetId
                    required property bool widgetVisible
                    required property int col
                    required property int row
                    required property int colSpan
                    required property int rowSpan

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 6
                        Text {
                            text: widgetId + " (" + col + "," + row + " • " + colSpan + "x" + rowSpan + ")"
                            textFormat: Text.PlainText
                            color: "#EAF2FF"
                            font.pixelSize: 12
                            Layout.fillWidth: true
                        }
                        ZethropolButton {
                            text: "↑"
                            implicitWidth: 28
                            implicitHeight: 26
                            onClicked: if (root.workspaceModel) root.workspaceModel.moveWidgetOrderFromQml(widgetId, -1)
                        }
                        ZethropolButton {
                            text: "↓"
                            implicitWidth: 28
                            implicitHeight: 26
                            onClicked: if (root.workspaceModel) root.workspaceModel.moveWidgetOrderFromQml(widgetId, 1)
                        }
                        ZethropolButton {
                            text: widgetVisible ? "Gizle" : "Göster"
                            tone: widgetVisible ? "secondary" : "primary"
                            implicitHeight: 26
                            onClicked: if (root.workspaceModel) root.workspaceModel.setWidgetVisibleFromQml(widgetId, !widgetVisible)
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                ZethropolButton {
                    objectName: "resetWorkspaceBtn"
                    text: "Varsayılana Sıfırla"
                    tone: "danger"
                    onClicked: resetWorkspaceDialog.open()
                }
                Item { Layout.fillWidth: true }
                ZethropolButton {
                    text: "Kapat"
                    onClicked: widgetManagerDialog.close()
                }
            }
        }
    }

    Dialog {
        id: resetWorkspaceDialog
        objectName: "resetWorkspaceDialog"
        title: "Yerleşimi Sıfırla"
        modal: true
        width: 400
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Text {
            width: resetWorkspaceDialog.availableWidth
            text: "Tüm widget konumları, boyutları ve görünüm modu varsayılan ayarlara sıfırlanacak. Onaylıyor musunuz?"
            textFormat: Text.PlainText
            color: "#EAF2FF"
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (root.workspaceModel) {
                root.workspaceModel.resetToDefaultFromQml()
            }
        }
    }

    Dialog {
        id: renameDialog
        objectName: "renameDeviceDialog"
        title: "Cihaz Adını Değiştir"
        modal: true
        width: 400
        anchors.centerIn: Overlay.overlay
        property string targetDeviceId: ""
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: TextField {
            id: renameInput
            placeholderText: "Yeni cihaz rumuzu"
            color: "#EAF2FF"
            background: Rectangle {
                radius: 8
                color: "#0E173D"
                border.width: 1
                border.color: "#2A448A"
            }
        }
        onAccepted: {
            if (root.controller && targetDeviceId.length > 0) {
                root.controller.renameDevice(targetDeviceId, renameInput.text)
            }
        }
    }

    Dialog {
        id: disconnectConfirmDialog
        objectName: "disconnectConfirmDialog"
        title: "Bağlantıyı Kes"
        modal: true
        width: 400
        anchors.centerIn: Overlay.overlay
        property string targetDeviceId: ""
        property string targetDeviceName: ""
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Text {
            width: disconnectConfirmDialog.availableWidth
            text: disconnectConfirmDialog.targetDeviceName + " cihazının aktif bağlantısı durdurulacak. Devam edilsin mi?"
            textFormat: Text.PlainText
            color: "#EAF2FF"
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (root.controller && targetDeviceId.length > 0) {
                root.controller.disconnectDevice(targetDeviceId)
            }
        }
    }

    TransferWindow {
        id: transferWindow
        controller: root.controller
        visible: false
    }

    AppLibraryDialog {
        id: appLibraryDialog
        controller: root.controller
    }

    StorageOverviewDialog {
        id: storageOverviewDialog
        controller: root.controller
    }

    PerformanceDialog {
        id: performanceDialog
        controller: root.controller
    }

    Dialog {
        id: exitTransferGuardDialog
        objectName: "exitTransferGuardDialog"
        title: "Aktif Dosya Aktarımı Devam Ediyor"
        modal: true
        width: 440
        anchors.centerIn: Overlay.overlay
        contentItem: ColumnLayout {
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: "Devam eden dosya aktarımı var. Uygulamadan çıkmadan önce ne yapmak istersiniz?"
                textFormat: Text.PlainText
                color: "#EAF2FF"
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ZethropolButton {
                    text: "Aktarıma Geri Dön"
                    tone: "primary"
                    Layout.fillWidth: true
                    onClicked: {
                        exitTransferGuardDialog.close()
                        transferWindow.show()
                    }
                }
                ZethropolButton {
                    text: "Aktarımı İptal Et ve Çık"
                    tone: "danger"
                    Layout.fillWidth: true
                    onClicked: {
                        if (root.controller) {
                            root.controller.cancelAllTransfers()
                        }
                        exitTransferGuardDialog.close()
                        if (!root.hasActiveTransfers) {
                            Qt.quit()
                        }
                    }
                }
            }
        }
    }

    NotificationCenterDialog {
        id: notificationCenterDialog
        objectName: "notificationCenterDialog"
        controller: root.controller
        onExportRequested: function(securityOnly) {
            notificationExportDialog.securityOnly = securityOnly
            notificationExportDialog.open()
        }
    }

    NotificationExportDialog {
        id: notificationExportDialog
        objectName: "notificationExportDialog"
        controller: root.controller
    }

    NotificationToastOverlay {
        id: notificationToastOverlay
        objectName: "notificationToastOverlay"
        controller: root.controller
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 18
        z: 100
    }

    Connections {
        target: root.controller
        function onNavigationRequested(screenName, deviceId) {
            notificationCenterDialog.close()
            if (screenName === "transfers") {
                transferWindow.show()
            } else if (screenName === "notifications" || screenName === "security") {
                if (root.controller && root.controller.notificationModel) {
                    root.controller.notificationModel.securityOnly = (screenName === "security")
                }
                notificationCenterDialog.open()
            }
        }
    }

    // Stage 2.4.25: User-confirmed KDE Connect -> Trusted Android Agent device merge dialog
    Dialog {
        id: linkKdeConnectDialog
        objectName: "linkKdeConnectDialog"
        modal: true
        anchors.centerIn: parent
        width: 460
        title: "KDE Connect Kaydını Android Agent ile Birleştir"

        property var sourceList: []
        property var targetList: []
        property string sourceDeviceId: (sourceCombo.currentIndex >= 0 && sourceCombo.currentIndex < sourceList.length)
                                        ? sourceList[sourceCombo.currentIndex].deviceId : ""
        property string sourceDisplayName: (sourceCombo.currentIndex >= 0 && sourceCombo.currentIndex < sourceList.length)
                                           ? sourceList[sourceCombo.currentIndex].displayName : ""
        property string targetDeviceId: (targetCombo.currentIndex >= 0 && targetCombo.currentIndex < targetList.length)
                                        ? targetList[targetCombo.currentIndex].deviceId : ""
        property string targetDisplayName: (targetCombo.currentIndex >= 0 && targetCombo.currentIndex < targetList.length)
                                           ? targetList[targetCombo.currentIndex].displayName : ""

        function refreshCandidates() {
            if (!root.controller) {
                sourceList = []
                targetList = []
                return
            }
            sourceList = root.controller.mergeableKdeConnectSources()
            targetList = root.controller.trustedAgentMergeTargets()
        }

        onOpened: {
            refreshCandidates()
            physicalDeviceConfirmCheck.checked = false
            updateDisplayNameCheck.checked = false
        }

        background: Rectangle {
            radius: 12
            color: "#091029"
            border.width: 1
            border.color: "#2A448A"
        }

        contentItem: ColumnLayout {
            spacing: 10
            Text {
                Layout.fillWidth: true
                text: "Kaynak (KDE Connect Kaydı):"
                textFormat: Text.PlainText
                color: "#93C5FD"
                font.pixelSize: 11
                font.bold: true
            }
            ComboBox {
                id: sourceCombo
                objectName: "linkSourceCombo"
                Layout.fillWidth: true
                model: linkKdeConnectDialog.sourceList
                textRole: "displayName"
                enabled: linkKdeConnectDialog.sourceList.length > 0
            }
            Text {
                Layout.fillWidth: true
                text: "Hedef (Trusted Android Agent Kaydı):"
                textFormat: Text.PlainText
                color: "#93C5FD"
                font.pixelSize: 11
                font.bold: true
            }
            ComboBox {
                id: targetCombo
                objectName: "linkTargetCombo"
                Layout.fillWidth: true
                model: linkKdeConnectDialog.targetList
                textRole: "displayName"
                enabled: linkKdeConnectDialog.targetList.length > 0
            }
            Text {
                Layout.fillWidth: true
                visible: linkKdeConnectDialog.sourceList.length === 0 || linkKdeConnectDialog.targetList.length === 0
                text: "Birleştirilebilir bir KDE Connect kaydı ve hedef Trusted Android Agent kaydı bulunamadı."
                textFormat: Text.PlainText
                color: "#FDE68A"
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                text: "Yalnızca KDE Connect taşıma bağlantısı hedef kayda aktarılır. Android Agent P-256 kimliği, Trusted durumu ve izinleri değiştirilmez; KDE Connect Trusted yetkisi kazanmaz."
                textFormat: Text.PlainText
                color: "#C6D8F0"
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
            CheckBox {
                id: physicalDeviceConfirmCheck
                objectName: "linkPhysicalDeviceConfirmCheck"
                checked: false
                text: "Bu iki kaydın aynı fiziksel cihaz olduğunu onaylıyorum."
            }
            CheckBox {
                id: updateDisplayNameCheck
                objectName: "linkUpdateDisplayNameCheck"
                checked: false
                text: linkKdeConnectDialog.sourceDisplayName.length > 0
                      ? ("Görünen adı '" + linkKdeConnectDialog.sourceDisplayName + "' olarak güncelle (isteğe bağlı)")
                      : "Görünen adı kaynak cihaz adıyla güncelle (isteğe bağlı)"
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                ZethropolButton {
                    text: "İptal"
                    onClicked: linkKdeConnectDialog.close()
                }
                ZethropolButton {
                    objectName: "linkConfirmMergeButton"
                    text: "Birleştir"
                    tone: "primary"
                    enabled: physicalDeviceConfirmCheck.checked
                             && linkKdeConnectDialog.sourceDeviceId.length > 0
                             && linkKdeConnectDialog.targetDeviceId.length > 0
                             && linkKdeConnectDialog.sourceDeviceId !== linkKdeConnectDialog.targetDeviceId
                    onClicked: {
                        if (root.controller) {
                            root.controller.linkExistingKdeConnectToDevice(
                                linkKdeConnectDialog.sourceDeviceId,
                                linkKdeConnectDialog.targetDeviceId,
                                updateDisplayNameCheck.checked,
                                true)
                        }
                        linkKdeConnectDialog.close()
                    }
                }
            }
        }
    }

    Connections {
        target: root.tray
        function onShowMainWindowRequested() {
            root.show()
            root.raise()
            root.requestActivate()
        }
        function onHideMainWindowRequested() {
            root.hide()
        }
        function onOpenNotificationsRequested() {
            notificationCenterDialog.open()
        }
        function onOpenTransfersRequested() {
            transferWindow.show()
        }
        function onOpenSettingsRequested() {
            root.show()
            root.activeWorkspace = "settings"
        }
        function onQuitBlockedByActiveTransfer() {
            root.show()
            exitTransferGuardDialog.open()
        }
    }
}
