import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import Zethropol.TV 1.0

ApplicationWindow {
    id: root
    objectName: "zethropolTvWindow"
    visible: true
    width: 1360
    height: 780
    minimumWidth: miniMode ? 380 : 920
    minimumHeight: miniMode ? 176 : 540
    title: miniMode
        ? (ChannelBridge.currentChannelName.length > 0
            ? (ChannelBridge.currentChannelName + " — Zethropol TV Mini")
            : "Zethropol TV — Mini Mod")
        : "Zethropol TV"
    color: "#0B132B"

    property bool sidebarOpen: true
    property bool epgPinned: true
    property bool osdActive: true
    property bool miniMode: false
    property int savedNormalWidth: 1360
    property int savedNormalHeight: 780
    property bool isFullScreen: root.visibility === Window.FullScreen
    property bool lastResolvedFromPage: false
    property bool pageFallbackTriedForChannel: false

    function setMiniMode(enabled) {
        if (root.miniMode === enabled) {
            return
        }
        if (enabled) {
            if (root.visibility === Window.FullScreen) {
                root.showNormal()
            }
            if (root.width >= 900 && root.height >= 500) {
                root.savedNormalWidth = root.width
                root.savedNormalHeight = root.height
            }
            root.miniMode = true
            root.width = 440
            root.height = 196
        } else {
            root.miniMode = false
            root.width = Math.max(920, root.savedNormalWidth)
            root.height = Math.max(540, root.savedNormalHeight)
            root.revealOsd()
        }
    }

    function toggleMiniMode() {
        root.setMiniMode(!root.miniMode)
    }

    function revealOsd() {
        root.osdActive = true
        osdHideTimer.restart()
    }

    function toggleFullScreen() {
        if (root.visibility === Window.FullScreen) {
            root.showNormal()
        } else {
            root.showFullScreen()
        }
        revealOsd()
    }

    Timer {
        id: osdHideTimer
        interval: 3500
        repeat: false
        running: true
        onTriggered: {
            if (!videoOsd.hovered && !epgBar.hovered && !importDialog.opened
                    && mpvPlayer.playbackState === "playing") {
                root.osdActive = false
            }
        }
    }

    Connections {
        target: ChannelBridge
        function onChannelSelected(streamUrl, name, tvgId) {
            root.lastResolvedFromPage = false
            root.pageFallbackTriedForChannel = false
            EpgBridge.setActiveChannel(tvgId, name)
            StreamResolverBridge.resolveChannel(
                streamUrl,
                ChannelBridge.currentChannelSourcePageUrl,
                name,
                false,
                ChannelBridge.currentChannelFallbackUrls)
            root.revealOsd()
        }
    }

    Connections {
        target: StreamResolverBridge
        function onResolvingChanged() {
            if (StreamResolverBridge.resolving) {
                mpvPlayer.setResolvingState(StreamResolverBridge.statusMessage)
            }
        }
        function onStreamResolvedWithHeaders(resolvedUrl, channelName, fromWebPage, httpReferer, httpUserAgent) {
            root.lastResolvedFromPage = fromWebPage
            mpvPlayer.playUrlWithOptions(resolvedUrl, httpReferer, httpUserAgent, ChannelBridge.currentChannelIsRadio)
            root.revealOsd()
        }
        function onResolveFailed(errorMessage, channelName, drmDetected) {
            mpvPlayer.setExternalError(errorMessage)
            root.revealOsd()
        }
    }

    // Automatic failover across the channel's remaining verified backup URLs whenever
    // the active stream hits a playback error (e.g., 403/404 or expired token).
    Connections {
        target: mpvPlayer
        function onPlaybackStateChanged() {
            if (mpvPlayer.playbackState === "error"
                    && !StreamResolverBridge.resolving) {
                if (StreamResolverBridge.hasPendingFallbacks) {
                    root.pageFallbackTriedForChannel = true
                    StreamResolverBridge.tryNextFallback(ChannelBridge.currentChannelName)
                } else if (!mpvPlayer.retrying && StreamResolverBridge.lastResolvedWasYoutube) {
                    const ytHint = StreamResolverBridge.youtubeDiagnosticMessage()
                    if (ytHint.length > 0 && mpvPlayer.errorMessage !== ytHint) {
                        mpvPlayer.setExternalError(ytHint)
                    }
                }
            }
        }
    }

    // Keyboard shortcuts (safe while typing in search field or modal dialogs)
    Shortcut {
        sequences: ["F", "F11"]
        enabled: !channelSidebar.searchFocused && !importDialog.opened && !removeConfirmDialog.opened
        onActivated: root.toggleFullScreen()
    }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (removeConfirmDialog.opened) {
                removeConfirmDialog.close()
            } else if (importDialog.opened) {
                importDialog.close()
            } else if (root.miniMode) {
                root.setMiniMode(false)
            } else if (root.isFullScreen) {
                root.showNormal()
            }
        }
    }
    Shortcut {
        sequences: ["Return", "Enter"]
        enabled: removeConfirmDialog.opened
        onActivated: removeConfirmDialog.confirmRemove()
    }
    Shortcut {
        sequence: "I"
        enabled: !channelSidebar.searchFocused && !importDialog.opened && !removeConfirmDialog.opened
        onActivated: root.toggleMiniMode()
    }
    Shortcut {
        sequence: "Space"
        enabled: !channelSidebar.searchFocused && !importDialog.opened && !removeConfirmDialog.opened
        onActivated: {
            mpvPlayer.togglePause()
            root.revealOsd()
        }
    }
    Shortcut {
        sequence: "M"
        enabled: !channelSidebar.searchFocused && !importDialog.opened && !removeConfirmDialog.opened
        onActivated: {
            mpvPlayer.muted = !mpvPlayer.muted
            root.revealOsd()
        }
    }
    Shortcut {
        sequences: ["Up", "PgUp"]
        enabled: !channelSidebar.searchFocused && !importDialog.opened && !removeConfirmDialog.opened
        onActivated: ChannelBridge.previousChannel()
    }
    Shortcut {
        sequences: ["Down", "PgDown"]
        enabled: !channelSidebar.searchFocused && !importDialog.opened && !removeConfirmDialog.opened
        onActivated: ChannelBridge.nextChannel()
    }
    Shortcut {
        sequence: "C"
        enabled: !channelSidebar.searchFocused && !importDialog.opened && !removeConfirmDialog.opened
        onActivated: {
            root.sidebarOpen = !root.sidebarOpen
            root.revealOsd()
        }
    }
    Shortcut {
        sequence: "E"
        enabled: !channelSidebar.searchFocused && !importDialog.opened && !removeConfirmDialog.opened
        onActivated: {
            root.epgPinned = !root.epgPinned
            root.revealOsd()
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        visible: !root.miniMode

        // Left / Center: Full-focus live TV stage
        Item {
            id: videoStage
            objectName: "videoStage"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            Rectangle {
                anchors.fill: parent
                color: "#06090f"
            }

            MpvItem {
                id: mpvPlayer
                objectName: "tvMpvPlayer"
                anchors.fill: parent
            }

            // Mouse movement wakes OSD; double-click toggles fullscreen
            MouseArea {
                id: stageMouseArea
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton
                onPositionChanged: root.revealOsd()
                onClicked: root.revealOsd()
                onDoubleClicked: root.toggleFullScreen()
            }

            // Top channel info header (auto-hides with OSD)
            Rectangle {
                id: topBanner
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 72
                visible: opacity > 0.01
                opacity: (root.osdActive || mpvPlayer.playbackState !== "playing") ? 1.0 : 0.0
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#d9080c12" }
                    GradientStop { position: 1.0; color: "#00080c12" }
                }

                Behavior on opacity {
                    NumberAnimation { duration: 180 }
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 22
                    anchors.rightMargin: 22
                    spacing: 14

                    Rectangle {
                        Layout.preferredWidth: 44
                        Layout.preferredHeight: 32
                        radius: 8
                        color: "#16243b"
                        border.color: "#2979FF"
                        border.width: 1
                        visible: ChannelBridge.currentChannelNumber > 0

                        Label {
                            anchors.centerIn: parent
                            text: ChannelBridge.currentChannelNumber < 10
                                ? ("0" + ChannelBridge.currentChannelNumber)
                                : String(ChannelBridge.currentChannelNumber)
                            color: "#e9f3ff"
                            font.pixelSize: 13
                            font.bold: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        RowLayout {
                            spacing: 10
                            Label {
                                objectName: "activeChannelTitleLabel"
                                text: ChannelBridge.currentChannelName.length > 0
                                    ? ChannelBridge.currentChannelName
                                    : "Zethropol TV"
                                color: "#F5F8FC"
                                font.pixelSize: 18
                                font.bold: true
                                elide: Text.ElideRight
                                Layout.maximumWidth: Math.max(240, videoStage.width - 360)
                            }

                            Rectangle {
                                visible: mpvPlayer.playbackState === "playing"
                                radius: 10
                                color: "#33ef4444"
                                border.color: "#ef4444"
                                border.width: 1
                                implicitWidth: liveRow.implicitWidth + 14
                                implicitHeight: 22

                                Row {
                                    id: liveRow
                                    anchors.centerIn: parent
                                    spacing: 6
                                    Rectangle {
                                        width: 7
                                        height: 7
                                        radius: 3.5
                                        color: "#ef4444"
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Label {
                                        text: "CANLI"
                                        color: "#fecaca"
                                        font.pixelSize: 10
                                        font.bold: true
                                    }
                                }
                            }
                        }

                        Label {
                            text: ChannelBridge.currentChannelGroup.length > 0
                                ? ChannelBridge.currentChannelGroup
                                : "Sağdaki listeden bir kanal seçin veya M3U kaynağı ekleyin"
                            color: "#8d98a5"
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }

                    // Quick Mini Mode button in top banner (Orbit Chrome surface)
                    Rectangle {
                        objectName: "topMiniModeButton"
                        radius: 9
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: topMiniMouse.containsMouse ? "#FFFFFF" : "#F5F8FC" }
                            GradientStop { position: 1.0; color: topMiniMouse.containsMouse ? "#CFE8FF" : "#DCE3EB" }
                        }
                        border.color: topMiniMouse.containsMouse ? "#00E5FF" : "#7EA8DC"
                        border.width: 1
                        implicitWidth: topMiniLbl.implicitWidth + 20
                        implicitHeight: 34

                        Label {
                            id: topMiniLbl
                            anchors.centerIn: parent
                            text: "▣ Mini Mod"
                            color: "#06102A"
                            font.pixelSize: 12
                            font.bold: true
                        }

                        MouseArea {
                            id: topMiniMouse
                            objectName: "topMiniModeMouseArea"
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.setMiniMode(true)
                        }
                    }

                    // Quick sidebar reopen button when collapsed
                    Rectangle {
                        visible: !root.sidebarOpen
                        radius: 8
                        color: reopenMouse.containsMouse ? "#1B2A4A" : "#cc111827"
                        border.color: reopenMouse.containsMouse ? "#2979FF" : "#303740"
                        border.width: 1
                        implicitWidth: reopenLabel.implicitWidth + 24
                        implicitHeight: 34

                        Label {
                            id: reopenLabel
                            anchors.centerIn: parent
                            text: "Kanallar (C)"
                            color: "#e9f3ff"
                            font.pixelSize: 12
                            font.bold: true
                        }

                        MouseArea {
                            id: reopenMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.sidebarOpen = true
                                root.revealOsd()
                            }
                        }
                    }
                }
            }

            // Radio stage card (shown when a radio station is playing in full TV mode)
            Rectangle {
                id: radioStageCard
                objectName: "radioStageOverlay"
                anchors.centerIn: parent
                width: Math.min(parent.width - 64, 440)
                implicitHeight: radioStageCol.implicitHeight + 40
                radius: 18
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#f20E173D" }
                    GradientStop { position: 1.0; color: "#f2070D26" }
                }
                border.color: "#2979FF"
                border.width: 1.5
                visible: ChannelBridge.currentChannelIsRadio
                         && !statusOverlay.visible
                         && !root.miniMode

                ColumnLayout {
                    id: radioStageCol
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 12

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        radius: 12
                        color: "#0E224D"
                        border.color: "#00E5FF"
                        border.width: 1
                        implicitWidth: radioBadgeRow.implicitWidth + 18
                        implicitHeight: 26

                        Row {
                            id: radioBadgeRow
                            anchors.centerIn: parent
                            spacing: 6
                            Label {
                                text: "♫ CANLI RADYO"
                                color: "#00E5FF"
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: ChannelBridge.currentChannelName
                        color: "#FFFFFF"
                        font.pixelSize: 22
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: ChannelBridge.currentChannelGroup + " • Ses Yayını"
                        color: "#B8D8FF"
                        font.pixelSize: 13
                    }

                    Rectangle {
                        objectName: "radioStageMiniModeButton"
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: 4
                        radius: 10
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: radioMiniMouse.containsMouse ? "#00E5FF" : "#FFFFFF" }
                            GradientStop { position: 1.0; color: radioMiniMouse.containsMouse ? "#2979FF" : "#CFE0F6" }
                        }
                        border.color: "#00E5FF"
                        border.width: 1.5
                        implicitWidth: radioMiniLbl.implicitWidth + 28
                        implicitHeight: 38

                        Label {
                            id: radioMiniLbl
                            anchors.centerIn: parent
                            text: "▣ Mini Moda Geç"
                            color: "#0B132B"
                            font.pixelSize: 13
                            font.bold: true
                        }

                        MouseArea {
                            id: radioMiniMouse
                            objectName: "radioStageMiniModeMouseArea"
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.setMiniMode(true)
                        }
                    }
                }
            }

            // Loading / Buffering / Error non-blocking status overlay
            Rectangle {
                id: statusOverlay
                objectName: "streamStatusOverlay"
                anchors.centerIn: parent
                width: Math.min(parent.width - 64, 480)
                implicitHeight: statusCol.implicitHeight + 36
                radius: 16
                color: "#e60d1420"
                border.color: mpvPlayer.playbackState === "error" ? "#ef4444" : "#2b3b54"
                border.width: 1
                visible: mpvPlayer.playbackState === "resolving"
                         || mpvPlayer.playbackState === "loading"
                         || mpvPlayer.playbackState === "buffering"
                         || mpvPlayer.playbackState === "error"
                         || StreamResolverBridge.resolving
                         || (mpvPlayer.playbackState === "idle" && ChannelBridge.currentChannelId.length === 0)

                ColumnLayout {
                    id: statusCol
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 10

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: {
                            if (StreamResolverBridge.resolving || mpvPlayer.playbackState === "resolving")
                                return "Resmi Canlı Akış Çözümleniyor..."
                            if (mpvPlayer.playbackState === "error")
                                return "Yayın Şu Anda Alınamıyor"
                            if (mpvPlayer.playbackState === "buffering")
                                return "Ara Belleğe Alınıyor..."
                            if (mpvPlayer.playbackState === "loading")
                                return "Canlı Yayına Bağlanılıyor..."
                            return "Zethropol TV Hazır"
                        }
                        color: mpvPlayer.playbackState === "error" ? "#fca5a5" : "#e9f3ff"
                        font.pixelSize: 16
                        font.bold: true
                    }

                    Label {
                        objectName: "streamErrorDetailLabel"
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        color: "#9aa7b8"
                        font.pixelSize: 13
                        text: {
                            if (StreamResolverBridge.resolving || mpvPlayer.playbackState === "resolving") {
                                return StreamResolverBridge.statusMessage.length > 0
                                    ? StreamResolverBridge.statusMessage
                                    : ChannelBridge.currentChannelName
                            }
                            if (mpvPlayer.playbackState === "error") {
                                return mpvPlayer.errorMessage.length > 0
                                    ? mpvPlayer.errorMessage
                                    : "Yayın şu anda alınamıyor / Yeniden deneniyor..."
                            }
                            if (mpvPlayer.playbackState === "loading" || mpvPlayer.playbackState === "buffering") {
                                return ChannelBridge.currentChannelName
                            }
                            return "Sağdaki kanal listesinden tek tıklamayla bir yayın başlatın."
                        }
                    }

                    BusyIndicator {
                        Layout.alignment: Qt.AlignHCenter
                        running: StreamResolverBridge.resolving
                                 || mpvPlayer.playbackState === "resolving"
                                 || mpvPlayer.playbackState === "loading"
                                 || mpvPlayer.playbackState === "buffering"
                                 || mpvPlayer.retrying
                        visible: running
                        implicitWidth: 32
                        implicitHeight: 32
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 10
                        visible: mpvPlayer.playbackState === "error" && !StreamResolverBridge.resolving

                        Rectangle {
                            radius: 8
                            color: retryMouse.containsMouse ? "#2596ff" : "#2979FF"
                            implicitWidth: retryLbl.implicitWidth + 24
                            implicitHeight: 34

                            Label {
                                id: retryLbl
                                anchors.centerIn: parent
                                text: "Tekrar Dene"
                                color: "#ffffff"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            MouseArea {
                                id: retryMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (ChannelBridge.currentChannelStreamUrl.length > 0) {
                                        mpvPlayer.retry()
                                    } else {
                                        StreamResolverBridge.resolveChannel(
                                            "",
                                            ChannelBridge.currentChannelSourcePageUrl,
                                            ChannelBridge.currentChannelName,
                                            true,
                                            ChannelBridge.currentChannelFallbackUrls)
                                    }
                                }
                            }
                        }

                        Rectangle {
                            visible: ChannelBridge.currentChannelSourcePageUrl.length > 0
                                     && ChannelBridge.currentChannelStreamUrl.length > 0
                            radius: 8
                            color: pageResolveMouse.containsMouse ? "#25344d" : "#182336"
                            border.color: "#2b4670"
                            border.width: 1
                            implicitWidth: pageResolveLbl.implicitWidth + 20
                            implicitHeight: 34

                            Label {
                                id: pageResolveLbl
                                anchors.centerIn: parent
                                text: "Sayfadan Çöz"
                                color: "#72F1FF"
                                font.pixelSize: 12
                                font.bold: true
                            }
                            MouseArea {
                                id: pageResolveMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: StreamResolverBridge.resolveChannel(
                                    "",
                                    ChannelBridge.currentChannelSourcePageUrl,
                                    ChannelBridge.currentChannelName,
                                    true,
                                    ChannelBridge.currentChannelFallbackUrls)
                            }
                        }

                        Rectangle {
                            radius: 8
                            color: nextErrMouse.containsMouse ? "#253142" : "#182130"
                            border.color: "#334155"
                            border.width: 1
                            implicitWidth: nextErrLbl.implicitWidth + 22
                            implicitHeight: 34

                            Label {
                                id: nextErrLbl
                                anchors.centerIn: parent
                                text: "Sonraki Kanal"
                                color: "#e2e8f0"
                                font.pixelSize: 12
                            }
                            MouseArea {
                                id: nextErrMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ChannelBridge.nextChannel()
                            }
                        }
                    }
                }
            }

            // Bottom stack: Auto-hide OSD bar + 2-hour live EPG timeline strip
            ColumnLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                spacing: 0

                VideoOsd {
                    id: videoOsd
                    objectName: "videoOsdBar"
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.bottomMargin: epgBar.visible ? 8 : 14
                    player: mpvPlayer
                    sidebarOpen: root.sidebarOpen
                    epgPinned: root.epgPinned
                    isFullScreen: root.isFullScreen
                    osdVisible: root.osdActive || mpvPlayer.playbackState !== "playing"

                    onRequestToggleSidebar: {
                        root.sidebarOpen = !root.sidebarOpen
                        root.revealOsd()
                    }
                    onRequestToggleEpg: {
                        root.epgPinned = !root.epgPinned
                        root.revealOsd()
                    }
                    onRequestToggleMiniMode: root.toggleMiniMode()
                    onRequestToggleFullScreen: root.toggleFullScreen()
                    onRequestOpenImport: importDialog.open()
                    onRequestPreviousChannel: ChannelBridge.previousChannel()
                    onRequestNextChannel: ChannelBridge.nextChannel()
                    onUserActivity: root.revealOsd()
                }

                EpgTimelineBar {
                    id: epgBar
                    objectName: "epgTimelineBar"
                    Layout.fillWidth: true
                    epgPinned: root.epgPinned
                    visible: root.epgPinned || root.osdActive
                    onTogglePinned: {
                        root.epgPinned = !root.epgPinned
                        root.revealOsd()
                    }
                    onRequestOpenImport: importDialog.open()
                    onUserActivity: root.revealOsd()
                }
            }
        }

        // Right Panel: Collapsible Interactive Channel List
        ChannelSidebar {
            id: channelSidebar
            objectName: "channelSidebar"
            Layout.fillHeight: true
            Layout.preferredWidth: root.sidebarOpen ? 340 : 0
            visible: Layout.preferredWidth > 0

            Behavior on Layout.preferredWidth {
                NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
            }

            onRequestCollapse: root.sidebarOpen = false
            onRequestOpenImport: importDialog.open()
            onRequestMiniMode: root.setMiniMode(true)
            onRequestRemoveChannel: function(channelId, channelName) {
                removeConfirmDialog.openForChannel(channelId, channelName)
            }
        }
    }

    MiniPlayerView {
        id: miniPlayerView
        anchors.fill: parent
        visible: root.miniMode
        player: mpvPlayer

        onRequestExitMiniMode: root.setMiniMode(false)
        onRequestPreviousChannel: {
            if (ChannelBridge.currentChannelIsRadio) {
                ChannelBridge.previousRadioChannel()
            } else {
                ChannelBridge.previousChannel()
            }
        }
        onRequestNextChannel: {
            if (ChannelBridge.currentChannelIsRadio) {
                ChannelBridge.nextRadioChannel()
            } else {
                ChannelBridge.nextChannel()
            }
        }
    }

    SourceImportDialog {
        id: importDialog
        objectName: "sourceImportDialog"
        anchors.centerIn: Overlay.overlay
    }

    Popup {
        id: removeConfirmDialog
        objectName: "removeChannelConfirmDialog"
        anchors.centerIn: Overlay.overlay
        width: Math.min(root.width - 48, 420)
        modal: true
        focus: true
        padding: 0
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        property string pendingChannelId: ""
        property string pendingChannelName: ""

        function openForChannel(channelId, channelName) {
            pendingChannelId = channelId
            pendingChannelName = channelName
            open()
        }

        function confirmRemove() {
            if (pendingChannelId.length > 0) {
                ChannelBridge.removeChannel(pendingChannelId)
            }
            pendingChannelId = ""
            pendingChannelName = ""
            close()
        }

        onClosed: {
            pendingChannelId = ""
            pendingChannelName = ""
        }

        Overlay.modal: Rectangle {
            color: "#b3050818"
        }

        background: Rectangle {
            radius: 16
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#0E173D" }
                GradientStop { position: 1.0; color: "#080E29" }
            }
            border.color: "#2979FF"
            border.width: 1.5

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: 1
                height: 3
                radius: 2
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "#00E5FF" }
                    GradientStop { position: 0.5; color: "#2979FF" }
                    GradientStop { position: 1.0; color: "#00E5FF" }
                }
            }
        }

        contentItem: ColumnLayout {
            id: confirmCol
            spacing: 14

            Item { Layout.preferredHeight: 6 }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                spacing: 10

                Rectangle {
                    Layout.preferredWidth: 32
                    Layout.preferredHeight: 32
                    radius: 8
                    color: "#2D2110"
                    border.color: "#F59E0B"
                    border.width: 1

                    Label {
                        anchors.centerIn: parent
                        text: "!"
                        color: "#FCD34D"
                        font.pixelSize: 16
                        font.bold: true
                    }
                }

                Label {
                    Layout.fillWidth: true
                    text: "Kanalı Kaldır"
                    color: "#FFFFFF"
                    font.pixelSize: 16
                    font.bold: true
                }
            }

            Label {
                objectName: "removeChannelConfirmMessage"
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                wrapMode: Text.WordWrap
                text: "\"" + removeConfirmDialog.pendingChannelName + "\" kanalını listeden kaldırmak istiyor musunuz?"
                color: "#FFFFFF"
                font.pixelSize: 13
            }

            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                wrapMode: Text.WordWrap
                text: "Varsayılan kanallar daha sonra 'Gizlenenleri Geri Al' ile geri yüklenebilir."
                color: "#B8D8FF"
                font.pixelSize: 11
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                Layout.bottomMargin: 18
                Layout.topMargin: 4
                spacing: 10

                Item { Layout.fillWidth: true }

                Rectangle {
                    objectName: "removeChannelCancelButton"
                    radius: 9
                    implicitWidth: cancelLbl.implicitWidth + 26
                    implicitHeight: 34
                    color: cancelMouse.containsMouse ? "#1b2e66" : "#0B132B"
                    border.color: cancelMouse.containsMouse ? "#00E5FF" : "#2979FF"
                    border.width: 1

                    Label {
                        id: cancelLbl
                        anchors.centerIn: parent
                        text: "İptal"
                        color: "#FFFFFF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    MouseArea {
                        id: cancelMouse
                        objectName: "removeChannelCancelMouseArea"
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: removeConfirmDialog.close()
                    }
                }

                Rectangle {
                    objectName: "removeChannelConfirmButton"
                    radius: 9
                    implicitWidth: confirmLbl.implicitWidth + 26
                    implicitHeight: 34
                    color: confirmMouse.containsMouse ? "#e11d48" : "#be123c"
                    border.color: confirmMouse.containsMouse ? "#fda4af" : "#fb7185"
                    border.width: 1

                    Label {
                        id: confirmLbl
                        anchors.centerIn: parent
                        text: "Kaldır"
                        color: "#FFFFFF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    MouseArea {
                        id: confirmMouse
                        objectName: "removeChannelConfirmMouseArea"
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: removeConfirmDialog.confirmRemove()
                    }
                }
            }
        }
    }
}
