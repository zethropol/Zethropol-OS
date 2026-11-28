import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Controls.ApplicationWindow {
    id: win
    objectName: "zciChatMainWindow"
    visible: true
    width: 1240
    height: 760
    minimumWidth: 920
    minimumHeight: 580
    title: "Zethropol ZCI · ANCHA Orbit"
    color: "#060b16"

    readonly property bool bridgeReady: Boolean(typeof ChatBridge !== "undefined" && ChatBridge !== null)
    readonly property bool isThinking: Boolean(win.bridgeReady && ChatBridge.isSending)
    readonly property bool hasError: Boolean(win.bridgeReady && ChatBridge.errorMessage.length > 0)
    readonly property bool isActiveRuntime: Boolean(win.bridgeReady && ChatBridge.runtimeState === "Active")
    property bool sidebarExpanded: true

    readonly property color accentPrimary: hasError ? "#f87171" : (isThinking ? "#a855f7" : "#00e5ff")
    readonly property color accentSecondary: hasError ? "#fb923c" : (isThinking ? "#38bdf8" : "#3b82f6")

    Rectangle {
        anchors.fill: parent
        color: "#060b16"

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 260
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(0, 229 / 255, 1.0, 0.12) }
                GradientStop { position: 0.5; color: Qt.rgba(59 / 255, 130 / 255, 246 / 255, 0.06) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        Canvas {
            anchors.fill: parent
            opacity: 0.14
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.strokeStyle = "#1e3a5f"
                ctx.lineWidth = 1
                var step = 44
                for (var x = 0; x < width; x += step) {
                    ctx.beginPath()
                    ctx.moveTo(x, 0)
                    ctx.lineTo(x, height)
                    ctx.stroke()
                }
                for (var y = 0; y < height; y += step) {
                    ctx.beginPath()
                    ctx.moveTo(0, y)
                    ctx.lineTo(width, y)
                    ctx.stroke()
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        Rectangle {
            objectName: "zciChatHeaderBar"
            Layout.fillWidth: true
            implicitHeight: 56
            radius: 14
            color: Qt.rgba(10 / 255, 18 / 255, 34 / 255, 0.88)
            border.width: 1
            border.color: Qt.rgba(0, 229 / 255, 1.0, 0.25)

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 14
                spacing: 10

                Controls.Button {
                    objectName: "toggleSidebarButton"
                    implicitWidth: 34
                    implicitHeight: 34
                    text: win.sidebarExpanded ? "▸" : "▾"
                    onClicked: win.sidebarExpanded = !win.sidebarExpanded
                    background: Rectangle {
                        radius: 9
                        color: parent.hovered ? Qt.rgba(0, 229 / 255, 1.0, 0.20) : Qt.rgba(15 / 255, 28 / 255, 50 / 255, 0.8)
                        border.width: 1
                        border.color: Qt.rgba(0, 229 / 255, 1.0, 0.30)
                    }
                    contentItem: Controls.Label {
                        text: parent.text
                        color: "#7dd3fc"
                        font.pixelSize: 14
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Rectangle {
                    width: 10
                    height: 10
                    radius: 5
                    color: win.accentPrimary
                }

                ColumnLayout {
                    spacing: 1
                    Controls.Label {
                        objectName: "appTitleLabel"
                        text: "ZETHROPOL ZCI · ORBIT"
                        color: "#f8fafc"
                        font.pixelSize: 15
                        font.bold: true
                        font.letterSpacing: 0.8
                    }
                    Controls.Label {
                        objectName: "statusBannerLabel"
                        text: win.bridgeReady ? ChatBridge.statusBanner : "Yerel D-Bus bağlantısı bekleniyor"
                        color: "#94a3b8"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }

                Item { Layout.fillWidth: true }

                Rectangle {
                    objectName: "runtimeStateBadge"
                    radius: 8
                    implicitHeight: 26
                    implicitWidth: runtimeBadgeLbl.implicitWidth + 16
                    color: win.isActiveRuntime ? Qt.rgba(0, 229 / 255, 1.0, 0.18) : Qt.rgba(34 / 255, 197 / 255, 94 / 255, 0.16)
                    border.width: 1
                    border.color: win.isActiveRuntime ? Qt.rgba(0, 229 / 255, 1.0, 0.55) : Qt.rgba(74 / 255, 222 / 255, 128 / 255, 0.45)

                    Controls.Label {
                        id: runtimeBadgeLbl
                        objectName: "runtimeStateLabel"
                        anchors.centerIn: parent
                        text: win.bridgeReady ? (ChatBridge.runtimeState + " · " + ChatBridge.activeVramMb + " MiB VRAM") : "Standby"
                        color: "#e2e8f0"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }

                Rectangle {
                    objectName: "hardwareProfileBadge"
                    radius: 8
                    implicitHeight: 26
                    implicitWidth: hwBadgeLbl.implicitWidth + 14
                    color: Qt.rgba(124 / 255, 77 / 255, 1.0, 0.20)
                    border.width: 1
                    border.color: Qt.rgba(167 / 255, 139 / 255, 250 / 255, 0.45)

                    Controls.Label {
                        id: hwBadgeLbl
                        objectName: "hardwareProfileLabel"
                        anchors.centerIn: parent
                        text: win.bridgeReady ? ChatBridge.hardwareProfile : "dev-baseline"
                        color: "#ddd6fe"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }

                Repeater {
                    model: [
                        { id: "loopback", label: "Loopback" },
                        { id: "isolated", label: "İzole" },
                        { id: "noshell", label: "Komut Kapalı" },
                        { id: "privacy", label: "Şifreli 0600" }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        objectName: "securityBadge_" + modelData.id
                        radius: 8
                        implicitHeight: 24
                        implicitWidth: secLbl.implicitWidth + 12
                        color: Qt.rgba(12 / 255, 22 / 255, 40 / 255, 0.78)
                        border.width: 1
                        border.color: Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.24)

                        Controls.Label {
                            id: secLbl
                            anchors.centerIn: parent
                            text: modelData.label
                            color: "#7dd3fc"
                            font.pixelSize: 10
                            font.bold: true
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            Rectangle {
                objectName: "chatSidebar"
                visible: win.sidebarExpanded
                Layout.preferredWidth: win.sidebarExpanded ? 230 : 0
                Layout.fillHeight: true
                radius: 14
                color: Qt.rgba(10 / 255, 18 / 255, 34 / 255, 0.84)
                border.width: 1
                border.color: Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.20)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8

                    Controls.Button {
                        id: newSessionBtn
                        objectName: "newSessionButton"
                        Layout.fillWidth: true
                        implicitHeight: 36
                        text: "+ Yeni Yörünge Sohbeti"
                        onClicked: {
                            if (win.bridgeReady) {
                                ChatBridge.createSession("Yeni ZCI Sohbeti")
                            }
                        }
                        background: Rectangle {
                            radius: 9
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: newSessionBtn.hovered ? "#00b8d4" : "#0284c7" }
                                GradientStop { position: 1.0; color: newSessionBtn.hovered ? "#3b82f6" : "#2563eb" }
                            }
                        }
                        contentItem: Controls.Label {
                            text: parent.text
                            color: "#ffffff"
                            font.bold: true
                            font.pixelSize: 11
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Controls.Label {
                        text: "OTURUMLLAR"
                        color: "#64748b"
                        font.pixelSize: 10
                        font.bold: true
                        font.letterSpacing: 1.1
                    }

                    ListView {
                        objectName: "sessionsListView"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 6
                        model: win.bridgeReady ? ChatBridge.sessions : []

                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool selected: win.bridgeReady && ChatBridge.activeSessionId === modelData.session_id
                            width: ListView.view ? ListView.view.width : 208
                            height: 44
                            radius: 9
                            color: selected ? Qt.rgba(0, 229 / 255, 1.0, 0.14) : Qt.rgba(15 / 255, 26 / 255, 46 / 255, 0.55)
                            border.width: 1
                            border.color: selected ? Qt.rgba(0, 229 / 255, 1.0, 0.52) : Qt.rgba(148 / 255, 185 / 255, 255 / 255, 0.12)

                            Rectangle {
                                visible: selected
                                width: 3
                                height: 24
                                radius: 2
                                anchors.left: parent.left
                                anchors.leftMargin: 4
                                anchors.verticalCenter: parent.verticalCenter
                                color: "#00e5ff"
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.leftMargin: selected ? 12 : 8
                                anchors.rightMargin: 8
                                anchors.topMargin: 6
                                anchors.bottomMargin: 6
                                spacing: 1
                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: modelData.title || "ZCI Sohbeti"
                                    color: "#f1f5f9"
                                    font.pixelSize: 12
                                    font.bold: selected
                                    elide: Text.ElideRight
                                }
                                Controls.Label {
                                    objectName: "sessionMessageCountLabel"
                                    Layout.fillWidth: true
                                    readonly property int msgCount: {
                                        if (modelData.message_count !== undefined && modelData.message_count !== null) {
                                            return Number(modelData.message_count)
                                        }
                                        if (modelData.messageCount !== undefined && modelData.messageCount !== null) {
                                            return Number(modelData.messageCount)
                                        }
                                        return 0
                                    }
                                    text: msgCount + " ileti"
                                    color: selected ? "#7dd3fc" : "#94a3b8"
                                    font.pixelSize: 10
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (win.bridgeReady) {
                                        ChatBridge.selectSession(modelData.session_id)
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: ctxCol.implicitHeight + 12
                        radius: 9
                        color: Qt.rgba(6 / 255, 11 / 255, 22 / 255, 0.78)
                        border.width: 1
                        border.color: Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.16)

                        ColumnLayout {
                            id: ctxCol
                            anchors.fill: parent
                            anchors.margins: 7
                            spacing: 3

                            Controls.CheckBox {
                                id: sysCtxCheck
                                objectName: "systemContextToggle"
                                Layout.fillWidth: true
                                text: "Sistem Bağlamı"
                                checked: win.bridgeReady ? ChatBridge.includeSystemContext : false
                                onToggled: {
                                    if (win.bridgeReady) {
                                        ChatBridge.includeSystemContext = checked
                                    }
                                }
                                contentItem: Controls.Label {
                                    leftPadding: sysCtxCheck.indicator.width + 6
                                    text: sysCtxCheck.text
                                    color: "#e2e8f0"
                                    font.pixelSize: 11
                                    font.bold: true
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                text: "Salt-okunur donanımı ve durum özeti ekler."
                                color: "#64748b"
                                font.pixelSize: 9
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    Controls.Button {
                        objectName: "clearHistoryButton"
                        Layout.fillWidth: true
                        implicitHeight: 32
                        text: "Geçmişi Temizle"
                        onClicked: {
                            if (win.bridgeReady) {
                                ChatBridge.clearActiveSession()
                            }
                        }
                        background: Rectangle {
                            radius: 9
                            color: parent.hovered ? Qt.rgba(239 / 255, 68 / 255, 68 / 255, 0.26) : Qt.rgba(239 / 255, 68 / 255, 68 / 255, 0.14)
                            border.width: 1
                            border.color: Qt.rgba(248 / 255, 113 / 255, 113 / 255, 0.38)
                        }
                        contentItem: Controls.Label {
                            text: parent.text
                            color: "#fecaca"
                            font.pixelSize: 11
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            Rectangle {
                objectName: "chatMainPane"
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 14
                color: Qt.rgba(10 / 255, 18 / 255, 34 / 255, 0.84)
                border.width: 1
                border.color: Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.22)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    Rectangle {
                        objectName: "errorBanner"
                        visible: win.hasError
                        Layout.fillWidth: true
                        implicitHeight: Math.max(36, errRow.implicitHeight + 12)
                        radius: 9
                        color: Qt.rgba(239 / 255, 68 / 255, 68 / 255, 0.18)
                        border.width: 1
                        border.color: Qt.rgba(248 / 255, 113 / 255, 113 / 255, 0.48)

                        RowLayout {
                            id: errRow
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 8
                            spacing: 8

                            Controls.Label {
                                id: errBannerLbl
                                objectName: "errorBannerLabel"
                                Layout.fillWidth: true
                                text: win.bridgeReady ? ChatBridge.errorMessage : ""
                                color: "#fecaca"
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }

                            Controls.Button {
                                objectName: "dismissErrorButton"
                                implicitHeight: 24
                                text: "Kapat"
                                onClicked: {
                                    if (win.bridgeReady) {
                                        ChatBridge.clearError()
                                    }
                                }
                                background: Rectangle {
                                    radius: 6
                                    color: Qt.rgba(239 / 255, 68 / 255, 68 / 255, 0.28)
                                }
                                contentItem: Controls.Label {
                                    text: parent.text
                                    color: "#fee2e2"
                                    font.pixelSize: 10
                                    font.bold: true
                                    leftPadding: 8
                                    rightPadding: 8
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                        }
                    }

                    Rectangle {
                        objectName: "sendingIndicatorBanner"
                        visible: win.isThinking
                        Layout.fillWidth: true
                        implicitHeight: 32
                        radius: 9
                        color: Qt.rgba(168 / 255, 85 / 255, 247 / 255, 0.16)
                        border.width: 1
                        border.color: Qt.rgba(192 / 255, 132 / 255, 252 / 255, 0.45)

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 8

                            Controls.BusyIndicator {
                                running: win.isThinking
                                implicitWidth: 16
                                implicitHeight: 16
                            }

                            Controls.Label {
                                objectName: "sendingStatusLabel"
                                Layout.fillWidth: true
                                text: (win.bridgeReady && ChatBridge.sendingStatusText.length > 0) ? ChatBridge.sendingStatusText : "Orbit yerel model üzerinde yanıt hazırlıyor..."
                                color: "#e9d5ff"
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }
                    }

                    ListView {
                        id: messagesView
                        objectName: "messagesListView"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 10
                        model: win.bridgeReady ? ChatBridge.messages : []

                        onCountChanged: {
                            if (count > 0) {
                                positionViewAtEnd()
                            }
                        }

                        delegate: Item {
                            required property var modelData
                            readonly property bool isUser: modelData.role === "user"
                            readonly property bool isNotice: modelData.role === "notice"
                            width: messagesView.width
                            height: bubbleRect.implicitHeight + 4

                            Rectangle {
                                id: bubbleRect
                                width: Math.min(parent.width * 0.86, Math.max(220, msgCol.implicitWidth + 24))
                                anchors.right: isUser ? parent.right : undefined
                                anchors.left: isUser ? undefined : parent.left
                                implicitHeight: msgCol.implicitHeight + 18
                                radius: 13
                                color: isNotice ? Qt.rgba(239 / 255, 68 / 255, 68 / 255, 0.18) : (isUser ? Qt.rgba(0, 184 / 255, 212 / 255, 0.18) : Qt.rgba(6 / 255, 12 / 255, 24 / 255, 0.90))
                                border.width: 1
                                border.color: isNotice ? Qt.rgba(248 / 255, 113 / 255, 113 / 255, 0.50) : (isUser ? Qt.rgba(0, 229 / 255, 1.0, 0.42) : Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.20))

                                ColumnLayout {
                                    id: msgCol
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    spacing: 4

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6
                                        Rectangle {
                                            width: 6
                                            height: 6
                                            radius: 3
                                            color: isNotice ? "#f87171" : (isUser ? "#00e5ff" : "#38bdf8")
                                        }
                                        Controls.Label {
                                            text: isNotice ? (modelData.title || "Uyarı / Engel") : (isUser ? "Sen" : "Orbit · ZCI")
                                            color: isNotice ? "#fca5a5" : (isUser ? "#67e8f9" : "#7dd3fc")
                                            font.pixelSize: 10
                                            font.bold: true
                                        }
                                        Item { Layout.fillWidth: true }
                                        Controls.Label {
                                            text: "salt-veri"
                                            color: "#475569"
                                            font.pixelSize: 9
                                        }
                                    }

                                    Controls.Label {
                                        Layout.fillWidth: true
                                        text: modelData.content || ""
                                        textFormat: isUser ? Text.PlainText : Text.MarkdownText
                                        color: isNotice ? "#fee2e2" : "#f8fafc"
                                        font.pixelSize: 13
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                        }

                        Controls.Label {
                            anchors.centerIn: parent
                            visible: messagesView.count === 0
                            width: Math.min(parent.width - 36, 420)
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            color: "#7c91ab"
                            font.pixelSize: 13
                            text: "Merhaba! Ben Orbit — Zethropol OS'un yerel ZCI yol arkadaşı.\nTamamen yerel ve şifreli (0600) çalışıyorum; bana kodlama, sistem mimarisi veya günlük fikirlerini sorabilirsin."
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Controls.TextField {
                            id: promptInput
                            objectName: "promptInputField"
                            Layout.fillWidth: true
                            implicitHeight: 42
                            placeholderText: "Orbit'e bir mesaj yazın..."
                            color: "#f8fafc"
                            placeholderTextColor: "#64748b"
                            font.pixelSize: 13
                            enabled: !win.isThinking
                            background: Rectangle {
                                radius: 11
                                color: Qt.rgba(6 / 255, 11 / 255, 22 / 255, 0.94)
                                border.width: 1
                                border.color: promptInput.activeFocus ? "#00e5ff" : Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.25)
                            }
                            onAccepted: {
                                if (win.bridgeReady && !ChatBridge.isSending && text.trim().length > 0) {
                                    const msg = text
                                    text = ""
                                    ChatBridge.sendMessage(msg, ChatBridge.maxOutputTokens > 0 ? ChatBridge.maxOutputTokens : 2048)
                                }
                            }
                        }

                        Controls.Button {
                            id: sendBtn
                            objectName: "sendButton"
                            implicitWidth: 118
                            implicitHeight: 42
                            text: win.isThinking ? "Hazırlanıyor..." : "Gönder"
                            enabled: promptInput.text.trim().length > 0 && !win.isThinking
                            onClicked: {
                                if (win.bridgeReady && !ChatBridge.isSending && promptInput.text.trim().length > 0) {
                                    const msg = promptInput.text
                                    promptInput.text = ""
                                    ChatBridge.sendMessage(msg, ChatBridge.maxOutputTokens > 0 ? ChatBridge.maxOutputTokens : 2048)
                                }
                            }
                            background: Rectangle {
                                radius: 11
                                gradient: Gradient {
                                    orientation: Gradient.Horizontal
                                    GradientStop { position: 0.0; color: sendBtn.enabled ? (sendBtn.hovered ? "#00e5ff" : "#0284c7") : "#1e293b" }
                                    GradientStop { position: 1.0; color: sendBtn.enabled ? (sendBtn.hovered ? "#38bdf8" : "#2563eb") : "#1e293b" }
                                }
                            }
                            contentItem: Controls.Label {
                                text: parent.text
                                color: parent.enabled ? "#ffffff" : "#64748b"
                                font.pixelSize: 12
                                font.bold: true
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }
                }
            }

            Rectangle {
                id: orbitStagePane
                objectName: "anchaOrbitStagePane"
                Layout.preferredWidth: 320
                Layout.fillHeight: true
                radius: 14
                color: Qt.rgba(8 / 255, 15 / 255, 30 / 255, 0.90)
                border.width: 1
                border.color: Qt.rgba(win.accentPrimary.r, win.accentPrimary.g, win.accentPrimary.b, 0.35)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        Controls.Label {
                            text: "ANCHA STAGE µ ORBIT"
                            color: "#7dd3fc"
                            font.pixelSize: 10
                            font.bold: true
                            font.letterSpacing: 1.1
                        }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            radius: 6
                            implicitHeight: 20
                            implicitWidth: stageStateLbl.implicitWidth + 10
                            color: Qt.rgba(win.accentPrimary.r, win.accentPrimary.g, win.accentPrimary.b, 0.16)
                            border.width: 1
                            border.color: Qt.rgba(win.accentPrimary.r, win.accentPrimary.g, win.accentPrimary.b, 0.45)

                            Controls.Label {
                                id: stageStateLbl
                                objectName: "orbitMoodLabel"
                                anchors.centerIn: parent
                                text: win.hasError ? "UYARI" : (win.isThinking ? "ANALİZ" : (win.isActiveRuntime ? "AKTİF" : "HAZIR"))
                                color: win.accentPrimary
                                font.pixelSize: 9
                                font.bold: true
                            }
                        }
                    }

                    Item {
                        id: stageViewport
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        property real orbitPhase: 0.0
                        property real hoverOffset: 0.0
                        property real pulseScale: 1.0

                        NumberAnimation on orbitPhase {
                            from: 0
                            to: Math.PI * 2
                            duration: win.isThinking ? 3200 : 11000
                            loops: Animation.Infinite
                            running: true
                        }

                        SequentialAnimation on hoverOffset {
                            loops: Animation.Infinite
                            running: true
                            NumberAnimation { from: -6; to: 6; duration: win.isThinking ? 1100 : 2400; easing.type: Easing.InOutSine }
                            NumberAnimation { from: 6; to: -6; duration: win.isThinking ? 1100 : 2400; easing.type: Easing.InOutSine }
                        }

                        SequentialAnimation on pulseScale {
                            loops: Animation.Infinite
                            running: true
                            NumberAnimation { from: 0.96; to: 1.05; duration: win.isThinking ? 900 : 2200; easing.type: Easing.InOutSine }
                            NumberAnimation { from: 1.05; to: 0.96; duration: win.isThinking ? 900 : 2200; easing.type: Easing.InOutSine }
                        }

                        onOrbitPhaseChanged: orbitalRingCanvas.requestPaint()

                        Canvas {
                            id: orbitalRingCanvas
                            anchors.fill: parent
                            Component.onCompleted: requestPaint()
                            onPaint: {
                                var ctx = getContext("2d")
                                ctx.clearRect(0, 0, width, height)
                                var cx = width * 0.5
                                var cy = height * 0.47
                                var baseR = Math.min(width, height) * 0.37

                                var grad = ctx.createRadialGradient(cx, cy, baseR * 0.1, cx, cy, baseR * 1.25)
                                if (win.hasError) {
                                    grad.addColorStop(0, "rgba(248, 113, 113, 0.24)")
                                } else if (win.isThinking) {
                                    grad.addColorStop(0, "rgba(168, 85, 247, 0.28)")
                                } else {
                                    grad.addColorStop(0, "rgba(0, 229, 255, 0.22)")
                                }
                                grad.addColorStop(1, "rgba(6, 11, 22, 0.0)")
                                ctx.fillStyle = grad
                                ctx.beginPath()
                                ctx.arc(cx, cy, baseR * 1.25, 0, Math.PI * 2)
                                ctx.fill()

                                ctx.save()
                                ctx.translate(cx, cy)
                                ctx.rotate(stageViewport.orbitPhase)
                                ctx.strokeStyle = win.isThinking ? "rgba(192, 132, 252, 0.45)" : "rgba(0, 229, 255, 0.34)"
                                ctx.lineWidth = 1.5
                                ctx.setLineDash([10, 8])
                                ctx.beginPath()
                                ctx.arc(0, 0, baseR * 1.06, 0, Math.PI * 2)
                                ctx.stroke()
                                ctx.restore()

                                ctx.save()
                                ctx.translate(cx, cy)
                                ctx.rotate(-0.32)
                                ctx.strokeStyle = win.isThinking ? "rgba(56, 189, 248, 0.55)" : "rgba(56, 189, 248, 0.32)"
                                ctx.lineWidth = 1.4
                                ctx.beginPath()
                                ctx.ellipse(-baseR * 1.16, -baseR * 0.36, baseR * 2.32, baseR * 0.72)
                                ctx.stroke()

                                var satX = Math.cos(stageViewport.orbitPhase * 2) * baseR * 1.16
                                var satY = Math.sin(stageViewport.orbitPhase * 2) * baseR * 0.36
                                ctx.fillStyle = win.isThinking ? "#e879f9" : "#00e5ff"
                                ctx.beginPath()
                                ctx.arc(satX, satY, 4.2, 0, Math.PI * 2)
                                ctx.fill()
                                ctx.restore()

                                var floorY = height * 0.87
                                ctx.strokeStyle = "rgba(0, 229, 255, 0.38)"
                                ctx.lineWidth = 1.6
                                ctx.beginPath()
                                ctx.ellipse(cx - baseR * 0.72, floorY - 12, baseR * 1.44, 24)
                                ctx.stroke()

                                ctx.strokeStyle = "rgba(56, 189, 248, 0.20)"
                                ctx.lineWidth = 1.0
                                ctx.beginPath()
                                ctx.ellipse(cx - baseR * 0.95, floorY - 16, baseR * 1.90, 32)
                                ctx.stroke()
                            }
                        }

                        Item {
                            id: orbitAvatarWrapper
                            width: Math.min(stageViewport.width * 0.82, 245)
                            height: Math.min(stageViewport.height * 0.76, 265)
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: (stageViewport.height - height) * 0.44 + stageViewport.hoverOffset
                            scale: stageViewport.pulseScale

                            Image {
                                id: orbitCaracterImage
                                objectName: "orbitCharacterImage"
                                anchors.fill: parent
                                source: "qrc:/icons/orbit.png"
                                fillMode: Image.PreserveAspectFit
                                smooth: true
                                mipmap: true
                            }

                            Rectangle {
                                visible: win.isThinking
                                width: parent.width * 0.34
                                height: 4
                                radius: 2
                                anchors.horizontalCenter: parent.horizontalCenter
                                y: parent.height * 0.38
                                color: "#e879f9"
                                opacity: 0.85
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: anchaCol.implicitHeight + 14
                        radius: 10
                        color: Qt.rgba(6 / 255, 11 / 255, 22 / 255, 0.82)
                        border.width: 1
                        border.color: Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.18)

                        ColumnLayout {
                            id: anchaCol
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                Controls.Label {
                                    text: "ZCI Çekirdek"
                                    color: "#94a3b8"
                                    font.pixelSize: 10
                                }
                                Item { Layout.fillWidth: true }
                                Controls.Label {
                                    text: win.bridgeReady ? ChatBridge.activeModelId : "gemma4-e4b"
                                    color: "#67e8f9"
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Controls.Label {
                                    text: "ZEPICA Görsel"
                                    color: "#94a3b8"
                                    font.pixelSize: 10
                                }
                                Item { Layout.fillWidth: true }
                                Controls.Label {
                                    text: "Orbit v0.1 · Sahne Aktif"
                                    color: "#7dd3fc"
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Controls.Label {
                                    text: "ZETONE Ses"
                                    color: "#94a3b8"
                                    font.pixelSize: 10
                                }
                                Item { Layout.fillWidth: true }
                                Controls.Label {
                                    text: "Yol Haritasında"
                                    color: "#a78bfa"
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
