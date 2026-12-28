import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
    id: studio
    objectName: "zepicaStudioView"

    property var currentProfiles: ZepicaBridge.profilesForMode(ZepicaBridge.activeMode)
    property string selectedProfileId: currentProfiles.length > 0 ? currentProfiles[0].id : "anime-cel"
    property string selectedBackend: "async" // "async" (default) | "local-dev" | "ancha-remote"
    property bool advancedExpanded: false
    property bool allowCpuFallback: true
    property bool controlsDrawerOpen: true
    property real promptUserHeight: -1
    property real negativeUserHeight: -1
    property string initImagePath: ""
    property string initImageSummary: ""
    property string maskImagePath: ""
    property string maskImageSummary: ""
    property string imageUploadError: ""
    property int denoiseStrengthPct: 75
    property int overlayScalePct: 64

    readonly property real adaptivePromptMaxHeight: Math.max(140, Math.min(360, height * 0.36))
    readonly property real adaptivePromptHeight: Math.max(
        72,
        Math.min(adaptivePromptMaxHeight,
                 promptUserHeight > 0 ? promptUserHeight : Math.round(Math.max(88, Math.min(180, height * 0.16))))
    )
    readonly property real adaptiveNegativeMaxHeight: Math.max(110, Math.min(260, height * 0.24))
    readonly property real adaptiveNegativeHeight: Math.max(
        52,
        Math.min(adaptiveNegativeMaxHeight,
                 negativeUserHeight > 0 ? negativeUserHeight : 68)
    )

    function loadInitImage(pathOrUrl) {
        imageUploadError = ""
        const res = ZepicaBridge.validateInputImage(pathOrUrl)
        if (!res || !res.ok) {
            imageUploadError = (res && res.error) ? res.error : "Görsel yüklenemedi."
            return false
        }
        initImagePath = res.path
        initImageSummary = res.fileName + " (" + res.width + "×" + res.height + ", " + res.format + ")"
        return true
    }

    function clearInitImage() {
        initImagePath = ""
        initImageSummary = ""
        maskImagePath = ""
        maskImageSummary = ""
        imageUploadError = ""
    }

    function loadMaskImage(pathOrUrl) {
        imageUploadError = ""
        const res = ZepicaBridge.validateInputImage(pathOrUrl)
        if (!res || !res.ok) {
            imageUploadError = (res && res.error) ? res.error : "Maske görseli yüklenemedi."
            return false
        }
        maskImagePath = res.path
        maskImageSummary = res.fileName + " (" + res.width + "×" + res.height + ")"
        return true
    }

    function clearMaskImage() {
        maskImagePath = ""
        maskImageSummary = ""
    }

    function applyCenterCircleMask() {
        imageUploadError = ""
        const res = ZepicaBridge.createCenterCircleMask(studio.initImagePath, studio.overlayScalePct)
        if (!res || !res.ok) {
            imageUploadError = (res && res.error) ? res.error : "Merkez maskesi oluşturulamadı."
            return false
        }
        maskImagePath = res.path
        maskImageSummary = "Katman Modu (Ön Sembol %" + res.diameterPct + " — taban logo kilitli)"
        denoiseStrengthPct = 85
        return true
    }

    FileDialog {
        id: initImageDialog
        title: "Kaynak Görsel Seç (PNG, JPG, WebP — maks. 25 MB)"
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: studio.loadInitImage(selectedFile.toString())
    }

    FileDialog {
        id: maskImageDialog
        title: "Inpainting Maske Görseli Seç (Beyaz = düzenle, Siyah = koru)"
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: studio.loadMaskImage(selectedFile.toString())
    }

    signal openModelHubRequested()
    signal openInDesignerRequested(string imagePath)

    readonly property bool compactLayout: width < 880

    function syncModeProfiles(modeStr) {
        ZepicaBridge.activeMode = modeStr
        currentProfiles = ZepicaBridge.profilesForMode(modeStr)
        if (currentProfiles.length > 0) {
            selectedProfileId = currentProfiles[0].id
            stepsSpin.value = currentProfiles[0].recommendedSteps
            widthSpin.value = currentProfiles[0].defaultWidth
            heightSpin.value = currentProfiles[0].defaultHeight
            cfgInput.text = modeStr === "photorealistic" ? "5.5" : "7.0"
        }
    }

    function activeProfileName() {
        for (let i = 0; i < currentProfiles.length; ++i) {
            if (currentProfiles[i].id === selectedProfileId) {
                return currentProfiles[i].displayName
            }
        }
        return selectedProfileId
    }

    function triggerGeneration() {
        if (ZepicaBridge.busy) {
            return
        }
        const parsedSeed = parseInt(seedInput.text.trim(), 10)
        const finalSeed = isNaN(parsedSeed) ? -1 : parsedSeed
        const parsedCfg = parseFloat(cfgInput.text.trim())
        const finalCfg = isNaN(parsedCfg)
            ? (ZepicaBridge.activeMode === "photorealistic" ? 5.5 : 7.0)
            : parsedCfg

        if (studio.selectedBackend === "async") {
            ZepicaBridge.submitAsyncGeneration(
                promptInput.text,
                negativeInput.text,
                ZepicaBridge.activeMode,
                studio.selectedProfileId,
                widthSpin.value,
                heightSpin.value,
                stepsSpin.value,
                finalCfg,
                finalSeed,
                ZepicaBridge.autoModelRouting ? "auto" : ZepicaBridge.selectedModelId,
                "auto",
                studio.allowCpuFallback,
                0,
                studio.initImagePath,
                studio.maskImagePath,
                studio.denoiseStrengthPct / 100.0
            )
            return
        }

        ZepicaBridge.generateImage(
            promptInput.text,
            negativeInput.text,
            ZepicaBridge.activeMode,
            studio.selectedProfileId,
            widthSpin.value,
            heightSpin.value,
            stepsSpin.value,
            finalCfg,
            finalSeed,
            studio.selectedBackend,
            anchaUrlInput.text
        )
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: ZepicaTheme.spacingMd

        // Top Studio Header Bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: topBarRow.implicitHeight + ZepicaTheme.spacingMd * 2
            radius: ZepicaTheme.radiusLg
            color: ZepicaTheme.bgSurface
            border.width: 1
            border.color: ZepicaTheme.borderSubtle

            RowLayout {
                id: topBarRow
                anchors.fill: parent
                anchors.margins: ZepicaTheme.spacingMd
                spacing: ZepicaTheme.spacingMd

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        text: "ZEPICA Studio"
                        textFormat: Text.PlainText
                        color: ZepicaTheme.textPrimary
                        font.pixelSize: 17
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Text {
                        text: "Profil: " + studio.activeProfileName()
                              + "  •  Durum: " + (ZepicaBridge.busy
                                  ? (ZepicaBridge.activeTaskState.length > 0 ? ZepicaBridge.activeTaskState : "running")
                                  : "Hazır")
                        textFormat: Text.PlainText
                        color: ZepicaTheme.textSecondary
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                ZethropolButton {
                    visible: studio.compactLayout
                    tone: "tertiary"
                    text: studio.controlsDrawerOpen ? "Kontrolleri Gizle" : "Kontroller"
                    onClicked: studio.controlsDrawerOpen = !studio.controlsDrawerOpen
                }

                ZethropolButton {
                    objectName: "modeAnimeButton"
                    text: "Anime"
                    checkable: true
                    checked: ZepicaBridge.activeMode === "anime"
                    enabled: !ZepicaBridge.busy
                    onClicked: studio.syncModeProfiles("anime")
                }

                ZethropolButton {
                    objectName: "modePhotoButton"
                    text: "Fotogerçekçi"
                    checkable: true
                    checked: ZepicaBridge.activeMode === "photorealistic"
                    enabled: !ZepicaBridge.busy
                    onClicked: studio.syncModeProfiles("photorealistic")
                }
            }
        }

        // Responsive Split Workspace
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: ZepicaTheme.spacingMd

            // Left Controls Panel
            Rectangle {
                id: controlsPanel
                objectName: "studioControlsPanel"
                visible: !studio.compactLayout || studio.controlsDrawerOpen
                Layout.preferredWidth: studio.compactLayout
                    ? Math.min(340, studio.width * 0.48)
                    : Math.min(410, Math.max(365, Math.round(studio.width * 0.34)))
                Layout.fillHeight: true
                radius: ZepicaTheme.radiusLg
                color: ZepicaTheme.bgSurface
                border.width: 1
                border.color: ZepicaTheme.borderSubtle
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: ZepicaTheme.spacingMd
                    spacing: ZepicaTheme.spacingSm

                    ScrollView {
                        id: controlsScroll
                        objectName: "studioControlsScroll"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: availableWidth
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                        ColumnLayout {
                            id: controlsColumn
                            width: controlsScroll.availableWidth
                            spacing: ZepicaTheme.spacingSm

                            Label {
                                text: "Stil Profili"
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                                font.bold: true
                            }

                            Flow {
                                Layout.fillWidth: true
                                spacing: ZepicaTheme.spacingXs

                                Repeater {
                                    model: studio.currentProfiles
                                    delegate: ZethropolButton {
                                        required property var modelData
                                        text: modelData.displayName.replace("Anime — ", "").replace("Fotogerçekçi — ", "")
                                        checkable: true
                                        checked: studio.selectedProfileId === modelData.id
                                        enabled: !ZepicaBridge.busy
                                        onClicked: {
                                            studio.selectedProfileId = modelData.id
                                            stepsSpin.value = modelData.recommendedSteps
                                            widthSpin.value = modelData.defaultWidth
                                            heightSpin.value = modelData.defaultHeight
                                        }
                                    }
                                }
                            }

                            // Active Model Selection (connected to ZepicaBridge.selectedModelId)
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: modelNoteCol.implicitHeight + 14
                                radius: ZepicaTheme.radiusSm
                                color: ZepicaTheme.bgSurfaceSecondary
                                border.width: 1
                                border.color: ZepicaTheme.borderSubtle

                                ColumnLayout {
                                    id: modelNoteCol
                                    anchors.fill: parent
                                    anchors.margins: 7
                                    spacing: 4
                                    property var autoPlan: ZepicaBridge.previewPipelineRoute(
                                        promptInput.text,
                                        ZepicaBridge.activeMode,
                                        studio.initImagePath,
                                        studio.maskImagePath
                                    )
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text {
                                            Layout.fillWidth: true
                                            text: ZepicaBridge.autoModelRouting ? "Otomatik Boru Hattı" : "Seçili Model (Manuel)"
                                            textFormat: Text.PlainText
                                            color: ZepicaBridge.autoModelRouting ? ZepicaTheme.accentPrimary : ZepicaTheme.textSecondary
                                            font.pixelSize: 11
                                            font.bold: true
                                        }
                                        ZethropolButton {
                                            objectName: "studioAutoRouteToggleButton"
                                            text: ZepicaBridge.autoModelRouting ? "Otomatik" : "Manuel"
                                            implicitHeight: 24
                                            leftPadding: 8
                                            rightPadding: 8
                                            enabled: !ZepicaBridge.busy
                                            onClicked: ZepicaBridge.autoModelRouting = !ZepicaBridge.autoModelRouting
                                        }
                                        ZethropolButton {
                                            objectName: "studioOpenModelHubButton"
                                            text: "Model Hub"
                                            implicitHeight: 24
                                            leftPadding: 8
                                            rightPadding: 8
                                            enabled: !ZepicaBridge.busy
                                            onClicked: studio.openModelHubRequested()
                                        }
                                    }
                                    Text {
                                        objectName: "studioSelectedModelLabel"
                                        Layout.fillWidth: true
                                        text: ZepicaBridge.autoModelRouting
                                            ? modelNoteCol.autoPlan.selectedModelId
                                            : ZepicaBridge.selectedModelId
                                        textFormat: Text.PlainText
                                        color: ZepicaTheme.textPrimary
                                        font.pixelSize: 12
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        objectName: "studioAutoPipelineLabel"
                                        visible: ZepicaBridge.autoModelRouting
                                        Layout.fillWidth: true
                                        text: modelNoteCol.autoPlan.intentLabelTr
                                            + " · "
                                            + (modelNoteCol.autoPlan.pipelineStages ? modelNoteCol.autoPlan.pipelineStages.join(" → ") : "txt2img")
                                        textFormat: Text.PlainText
                                        color: ZepicaTheme.textSecondary
                                        font.pixelSize: 10
                                        elide: Text.ElideRight
                                    }
                                }
                            }

                            Label {
                                text: "Görsel İstemi (Prompt) *"
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                                font.bold: true
                            }

                            Item {
                                id: promptContainer
                                objectName: "zepicaPromptContainer"
                                Layout.fillWidth: true
                                Layout.minimumHeight: 72
                                Layout.preferredHeight: studio.adaptivePromptHeight
                                Layout.maximumHeight: studio.adaptivePromptMaxHeight

                                Flickable {
                                    id: promptScroll
                                    anchors.fill: parent
                                    clip: true
                                    contentWidth: width
                                    contentHeight: Math.max(height, promptInput.implicitHeight)
                                    boundsBehavior: Flickable.StopAtBounds
                                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                                    ZepicaTextArea {
                                        id: promptInput
                                        objectName: "zepicaPromptInput"
                                        width: promptScroll.width
                                        height: Math.max(promptScroll.height, implicitHeight)
                                        enabled: !ZepicaBridge.busy
                                        placeholderText: ZepicaBridge.activeMode === "anime"
                                            ? "Örn: Grafit gökyüzü altında fütüristik şehirde anime kahramanı..."
                                            : "Örn: 85mm lens ile doğal gün ışığında stüdyo portresi..."
                                    }
                                }
                            }

                            Rectangle {
                                id: promptResizeHandle
                                objectName: "zepicaPromptResizeHandle"
                                Layout.fillWidth: true
                                Layout.preferredHeight: 8
                                radius: 4
                                color: promptResizeMouse.containsMouse || promptResizeMouse.pressed
                                    ? ZepicaTheme.borderFocus
                                    : ZepicaTheme.bgSurfaceSecondary

                                MouseArea {
                                    id: promptResizeMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.SizeVerCursor
                                    property real startY: 0
                                    property real startH: 0
                                    onPressed: function(mouse) {
                                        startY = mapToGlobal(mouse.x, mouse.y).y
                                        startH = promptContainer.height
                                    }
                                    onPositionChanged: function(mouse) {
                                        if (pressed) {
                                            const dy = mapToGlobal(mouse.x, mouse.y).y - startY
                                            studio.promptUserHeight = Math.max(72, Math.min(studio.adaptivePromptMaxHeight, startH + dy))
                                        }
                                    }
                                }
                            }

                            Label {
                                text: "Negatif İstem"
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                                font.bold: true
                            }

                            Item {
                                id: negativeContainer
                                objectName: "zepicaNegativeContainer"
                                Layout.fillWidth: true
                                Layout.minimumHeight: 52
                                Layout.preferredHeight: studio.adaptiveNegativeHeight
                                Layout.maximumHeight: studio.adaptiveNegativeMaxHeight

                                Flickable {
                                    id: negativeScroll
                                    anchors.fill: parent
                                    clip: true
                                    contentWidth: width
                                    contentHeight: Math.max(height, negativeInput.implicitHeight)
                                    boundsBehavior: Flickable.StopAtBounds
                                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                                    ZepicaTextArea {
                                        id: negativeInput
                                        objectName: "zepicaNegativeInput"
                                        width: negativeScroll.width
                                        height: Math.max(negativeScroll.height, implicitHeight)
                                        enabled: !ZepicaBridge.busy
                                        placeholderText: "Örn: bulanık, düşük çözünürlük, filigran, bozuk anatomi..."
                                    }
                                }
                            }

                            Rectangle {
                                id: negativeResizeHandle
                                objectName: "zepicaNegativeResizeHandle"
                                Layout.fillWidth: true
                                Layout.preferredHeight: 8
                                radius: 4
                                color: negativeResizeMouse.containsMouse || negativeResizeMouse.pressed
                                    ? ZepicaTheme.borderFocus
                                    : ZepicaTheme.bgSurfaceSecondary

                                MouseArea {
                                    id: negativeResizeMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.SizeVerCursor
                                    property real startY: 0
                                    property real startH: 0
                                    onPressed: function(mouse) {
                                        startY = mapToGlobal(mouse.x, mouse.y).y
                                        startH = negativeContainer.height
                                    }
                                    onPositionChanged: function(mouse) {
                                        if (pressed) {
                                            const dy = mapToGlobal(mouse.x, mouse.y).y - startY
                                            studio.negativeUserHeight = Math.max(52, Math.min(studio.adaptiveNegativeMaxHeight, startH + dy))
                                        }
                                    }
                                }
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: ZepicaTheme.spacingSm
                                rowSpacing: ZepicaTheme.spacingXs

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 3
                                    Label { text: "Genişlik (px)"; color: ZepicaTheme.textSecondary; font.pixelSize: 11 }
                                    ZepicaSpinBox {
                                        id: widthSpin
                                        objectName: "zepicaWidthSpin"
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        enabled: !ZepicaBridge.busy
                                        from: 256; to: 2048; stepSize: 64; value: 768
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 3
                                    Label { text: "Yükseklik (px)"; color: ZepicaTheme.textSecondary; font.pixelSize: 11 }
                                    ZepicaSpinBox {
                                        id: heightSpin
                                        objectName: "zepicaHeightSpin"
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        enabled: !ZepicaBridge.busy
                                        from: 256; to: 2048; stepSize: 64; value: 512
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 3
                                    Label { text: "Adım (Steps)"; color: ZepicaTheme.textSecondary; font.pixelSize: 11 }
                                    ZepicaSpinBox {
                                        id: stepsSpin
                                        objectName: "zepicaStepsSpin"
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        enabled: !ZepicaBridge.busy
                                        from: 1; to: 150; stepSize: 2; value: 28
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 3
                                    Label { text: "Seed (-1 = Oto)"; color: ZepicaTheme.textSecondary; font.pixelSize: 11 }
                                    ZepicaField {
                                        id: seedInput
                                        objectName: "zepicaSeedInput"
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        enabled: !ZepicaBridge.busy
                                        text: "-1"
                                    }
                                }
                            }

                            // Collapsible Advanced Settings (closed by default)
                            ZethropolButton {
                                objectName: "zepicaAdvancedToggleButton"
                                Layout.fillWidth: true
                                tone: "tertiary"
                                text: studio.advancedExpanded ? "Gelişmiş Ayarları Gizle" : "Gelişmiş Ayarlar"
                                onClicked: studio.advancedExpanded = !studio.advancedExpanded
                            }

                            ColumnLayout {
                                visible: studio.advancedExpanded
                                Layout.fillWidth: true
                                spacing: ZepicaTheme.spacingXs

                                Label { text: "CFG Scale"; color: ZepicaTheme.textSecondary; font.pixelSize: 11 }
                                ZepicaField {
                                    id: cfgInput
                                    objectName: "zepicaCfgInput"
                                    Layout.fillWidth: true
                                    enabled: !ZepicaBridge.busy
                                    text: "7.0"
                                }

                                Label { text: "Çalıştırma Yolu"; color: ZepicaTheme.textSecondary; font.pixelSize: 11 }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: ZepicaTheme.spacingXs
                                    ZethropolButton {
                                        objectName: "backendLocalDevButton"
                                        Layout.fillWidth: true
                                        text: "Önizleme"
                                        checkable: true
                                        checked: studio.selectedBackend === "local-dev"
                                        enabled: !ZepicaBridge.busy
                                        onClicked: studio.selectedBackend = "local-dev"
                                    }
                                    ZethropolButton {
                                        objectName: "backendAsyncButton"
                                        Layout.fillWidth: true
                                        text: "Asenkron"
                                        checkable: true
                                        checked: studio.selectedBackend === "async"
                                        enabled: !ZepicaBridge.busy
                                        onClicked: studio.selectedBackend = "async"
                                    }
                                    ZethropolButton {
                                        objectName: "backendAnchaButton"
                                        Layout.fillWidth: true
                                        text: "ANCHA"
                                        checkable: true
                                        checked: studio.selectedBackend === "ancha-remote"
                                        enabled: !ZepicaBridge.busy
                                        onClicked: studio.selectedBackend = "ancha-remote"
                                    }
                                }

                                CheckBox {
                                    id: cpuFallbackCheck
                                    objectName: "cpuFallbackCheckBox"
                                    visible: studio.selectedBackend === "async"
                                    checked: studio.allowCpuFallback
                                    enabled: !ZepicaBridge.busy
                                    hoverEnabled: true
                                    text: "CPU yedek yoluna izin ver"
                                    onToggled: studio.allowCpuFallback = checked

                                    indicator: Rectangle {
                                        implicitWidth: 18
                                        implicitHeight: 18
                                        x: cpuFallbackCheck.leftPadding
                                        y: parent.height / 2 - height / 2
                                        radius: 4
                                        color: !cpuFallbackCheck.enabled ? ZepicaTheme.darkChromeDisabled
                                             : (cpuFallbackCheck.checked ? ZepicaTheme.bgInput : ZepicaTheme.darkChromeTop)
                                        border.width: 1
                                        border.color: !cpuFallbackCheck.enabled ? ZepicaTheme.borderSubtle
                                                    : (cpuFallbackCheck.checked || cpuFallbackCheck.hovered || cpuFallbackCheck.activeFocus
                                                        ? ZepicaTheme.accentPrimary : ZepicaTheme.borderStrong)

                                        Text {
                                            anchors.centerIn: parent
                                            visible: cpuFallbackCheck.checked
                                            text: "✓"
                                            textFormat: Text.PlainText
                                            font.pixelSize: 12
                                            font.bold: true
                                            color: cpuFallbackCheck.enabled ? ZepicaTheme.accentPrimary : ZepicaTheme.textMuted
                                        }
                                    }

                                    contentItem: Text {
                                        text: cpuFallbackCheck.text
                                        textFormat: Text.PlainText
                                        color: cpuFallbackCheck.enabled ? ZepicaTheme.textSecondary : ZepicaTheme.textMuted
                                        font.pixelSize: 11
                                        verticalAlignment: Text.AlignVCenter
                                        leftPadding: cpuFallbackCheck.indicator.width + 6
                                    }
                                }

                                ZepicaField {
                                    id: anchaUrlInput
                                    visible: studio.selectedBackend === "ancha-remote"
                                    Layout.fillWidth: true
                                    enabled: !ZepicaBridge.busy
                                    placeholderText: "ANCHA Uç Noktası (örn. http://192.168.1.50:8420)"
                                }
                            }

                            Rectangle {
                                id: imageEditCard
                                objectName: "zepicaImageEditCard"
                                Layout.fillWidth: true
                                implicitHeight: imageEditCol.implicitHeight + 16
                                radius: ZepicaTheme.radiusSm
                                color: ZepicaTheme.bgSurfaceSecondary
                                border.width: 1
                                border.color: studio.initImagePath.length > 0 ? ZepicaTheme.borderFocus : ZepicaTheme.borderSubtle

                                ColumnLayout {
                                    id: imageEditCol
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 6

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Label {
                                            Layout.fillWidth: true
                                            text: studio.initImagePath.length > 0
                                                ? (studio.maskImagePath.length > 0 ? "Maskeli Düzenleme / Katman Modu" : "Birleşik Referans Tabanı (Kontext / Img2img)")
                                                : "Taban / Referans Görsel (İsteğe Bağlı)"
                                            color: ZepicaTheme.textPrimary
                                            font.pixelSize: 11
                                            font.bold: true
                                            elide: Text.ElideRight
                                        }

                                        ZethropolButton {
                                            id: zciBasePresetBtn
                                            objectName: "zepicaZciBasePresetBtn"
                                            visible: ZepicaBridge.builtinZciBaseLogoPath().length > 0
                                            text: "ZCI Tabanı"
                                            tone: "tertiary"
                                            enabled: !ZepicaBridge.busy
                                            onClicked: {
                                                const zciPath = ZepicaBridge.builtinZciBaseLogoPath()
                                                if (zciPath.length > 0 && studio.loadInitImage(zciPath)) {
                                                    studio.clearMaskImage()
                                                    studio.syncModeProfiles("photorealistic")
                                                    studio.selectedProfileId = "photo-logo-3d"
                                                }
                                            }
                                        }

                                        ZethropolButton {
                                            id: uploadImageBtn
                                            objectName: "zepicaUploadImageBtn"
                                            text: studio.initImagePath.length > 0 ? "Değiştir" : "Özel Taban Seç"
                                            enabled: !ZepicaBridge.busy
                                            onClicked: initImageDialog.open()
                                        }

                                        ZethropolButton {
                                            id: clearImageBtn
                                            objectName: "zepicaClearImageBtn"
                                            visible: studio.initImagePath.length > 0
                                            text: "Kaldır"
                                            enabled: !ZepicaBridge.busy
                                            onClicked: studio.clearInitImage()
                                        }
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: studio.initImagePath.length > 0
                                            ? (studio.initImageSummary + (studio.maskImagePath.length === 0
                                                ? " • Birleşik Referans Modu (her türlü taban logo/görsel ile uyumlu; beyaz arka plan + iç cepler otomatik şeffaflaşır)"
                                                : ""))
                                            : "Herhangi bir taban logo (PNG/JPG/WebP) veya ZCI tabanı seçilebilir; boş bırakılırsa sıfırdan üretir."
                                        color: ZepicaTheme.textSecondary
                                        font.pixelSize: 10
                                        wrapMode: Text.WordWrap
                                    }

                                    Image {
                                        id: initImagePreview
                                        objectName: "zepicaInitImagePreview"
                                        visible: studio.initImagePath.length > 0
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 96
                                        fillMode: Image.PreserveAspectFit
                                        asynchronous: true
                                        cache: false
                                        source: studio.initImagePath.length > 0 ? ("file://" + studio.initImagePath) : ""
                                    }

                                    RowLayout {
                                        visible: studio.initImagePath.length > 0
                                        Layout.fillWidth: true
                                        spacing: 8

                                        Label {
                                            text: "Değişim Gücü (%)"
                                            color: ZepicaTheme.textSecondary
                                            font.pixelSize: 10
                                        }

                                        ZepicaSpinBox {
                                            id: strengthSpin
                                            objectName: "zepicaStrengthSpin"
                                            Layout.preferredWidth: 96
                                            enabled: !ZepicaBridge.busy
                                            from: 10; to: 95; stepSize: 5
                                            value: studio.denoiseStrengthPct
                                            onValueModified: studio.denoiseStrengthPct = value
                                        }

                                        ZethropolButton {
                                            id: centerMaskBtn
                                            objectName: "zepicaCenterMaskBtn"
                                            text: "Dışı Kilitle (Merkez)"
                                            enabled: !ZepicaBridge.busy
                                            onClicked: studio.applyCenterCircleMask()
                                        }

                                        ZethropolButton {
                                            id: uploadMaskBtn
                                            objectName: "zepicaUploadMaskBtn"
                                            text: studio.maskImagePath.length > 0 ? "Maskeyi Değiştir" : "Maske Ekle"
                                            enabled: !ZepicaBridge.busy
                                            onClicked: maskImageDialog.open()
                                        }

                                        ZethropolButton {
                                            id: clearMaskBtn
                                            objectName: "zepicaClearMaskBtn"
                                            visible: studio.maskImagePath.length > 0
                                            text: "Maskeyi Kaldır"
                                            enabled: !ZepicaBridge.busy
                                            onClicked: studio.clearMaskImage()
                                        }
                                    }

                                    RowLayout {
                                        visible: studio.initImagePath.length > 0
                                        Layout.fillWidth: true
                                        spacing: 8

                                        Label {
                                            text: "Katman Boyutu (%)"
                                            color: ZepicaTheme.textSecondary
                                            font.pixelSize: 10
                                        }

                                        ZepicaSpinBox {
                                            id: overlayScaleSpin
                                            objectName: "zepicaOverlayScaleSpin"
                                            Layout.preferredWidth: 96
                                            enabled: !ZepicaBridge.busy
                                            from: 40; to: 80; stepSize: 2
                                            value: studio.overlayScalePct
                                            onValueModified: {
                                                studio.overlayScalePct = value
                                                if (studio.maskImagePath.indexOf("center_circle_mask_") >= 0) {
                                                    studio.applyCenterCircleMask()
                                                }
                                            }
                                        }
                                    }

                                    Label {
                                        visible: studio.maskImagePath.length > 0
                                        Layout.fillWidth: true
                                        text: "Maske: " + studio.maskImageSummary + " (beyaz alan düzenlenir)"
                                        color: ZepicaTheme.textSecondary
                                        font.pixelSize: 10
                                        wrapMode: Text.WordWrap
                                    }

                                    Label {
                                        visible: studio.imageUploadError.length > 0
                                        Layout.fillWidth: true
                                        text: studio.imageUploadError
                                        color: "#FF6B81"
                                        font.pixelSize: 10
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                        }
                    }

                    ZepicaTaskProgressBar {
                        Layout.fillWidth: true
                        busy: ZepicaBridge.busy
                        taskId: ZepicaBridge.activeTaskId
                        taskState: ZepicaBridge.activeTaskState
                        progress: ZepicaBridge.activeTaskProgress
                        onCancelRequested: ZepicaBridge.cancelActiveTask()
                    }

                    Rectangle {
                        visible: ZepicaBridge.lastError.length > 0
                        Layout.fillWidth: true
                        implicitHeight: errLbl.implicitHeight + 10
                        radius: ZepicaTheme.radiusSm
                        color: ZepicaTheme.dangerBg
                        border.width: 1
                        border.color: ZepicaTheme.dangerBorder
                        Text {
                            id: errLbl
                            anchors.fill: parent
                            anchors.margins: 5
                            text: ZepicaBridge.lastError
                            textFormat: Text.PlainText
                            color: ZepicaTheme.textPrimary
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }

                    ZethropolButton {
                        objectName: "zepicaGenerateButton"
                        Layout.fillWidth: true
                        implicitHeight: 40
                        text: ZepicaBridge.busy ? "Üretiliyor..." : "Görsel Üret"
                        tone: "primary"
                        enabled: !ZepicaBridge.busy
                        onClicked: studio.triggerGeneration()
                    }
                }
            }

            // Right Main Preview & History Workspace
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: ZepicaTheme.spacingMd

                // Primary Preview Canvas
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 260
                    radius: ZepicaTheme.radiusLg
                    color: ZepicaTheme.bgSurface
                    border.width: 1
                    border.color: ZepicaTheme.borderSubtle
                    clip: true

                    Image {
                        id: previewImg
                        objectName: "zepicaPreviewImage"
                        anchors.fill: parent
                        anchors.margins: ZepicaTheme.spacingMd
                        fillMode: Image.PreserveAspectFit
                        cache: false
                        source: ZepicaBridge.lastGeneratedImagePath.length > 0
                            ? ("file://" + ZepicaBridge.lastGeneratedImagePath)
                            : ""
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        visible: ZepicaBridge.lastGeneratedImagePath.length === 0
                        spacing: 4
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: ZepicaBridge.busy ? "Görsel üretiliyor..." : "Üretilen görsel burada görüntülenecek"
                            textFormat: Text.PlainText
                            color: ZepicaTheme.textPrimary
                            font.pixelSize: 14
                            font.bold: true
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Sol panelden prompt girerek üretimi başlatabilirsiniz."
                            textFormat: Text.PlainText
                            color: ZepicaTheme.textSecondary
                            font.pixelSize: 12
                        }
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 36
                        visible: ZepicaBridge.lastGeneratedSummary.length > 0 || ZepicaBridge.lastGeneratedImagePath.length > 0
                        color: Qt.rgba(0.04, 0.05, 0.07, 0.88)

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 8
                            spacing: 8

                            Text {
                                objectName: "zepicaPreviewSummary"
                                Layout.fillWidth: true
                                verticalAlignment: Text.AlignVCenter
                                text: ZepicaBridge.lastGeneratedSummary
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textPrimary
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }

                            ZethropolButton {
                                objectName: "zepicaOpenInDesignerBtn"
                                visible: ZepicaBridge.lastGeneratedImagePath.length > 0
                                text: "Designer'da Aç"
                                tone: "primary"
                                implicitHeight: 26
                                leftPadding: 10
                                rightPadding: 10
                                onClicked: studio.openInDesignerRequested(ZepicaBridge.lastGeneratedImagePath)
                            }
                        }
                    }
                }

                // Compact History Panel (preserves existing history behavior)
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 200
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
                            spacing: ZepicaTheme.spacingXs
                            Text {
                                text: "Üretim Geçmişi (" + ZepicaBridge.totalCount + ")"
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textPrimary
                                font.pixelSize: 13
                                font.bold: true
                            }
                            Item { Layout.fillWidth: true }
                            ZethropolButton {
                                text: "Tümü"
                                checkable: true
                                checked: ZepicaBridge.filterMode === "all"
                                implicitHeight: 26
                                onClicked: ZepicaBridge.filterMode = "all"
                            }
                            ZethropolButton {
                                text: "Anime"
                                checkable: true
                                checked: ZepicaBridge.filterMode === "anime"
                                implicitHeight: 26
                                onClicked: ZepicaBridge.filterMode = "anime"
                            }
                            ZethropolButton {
                                text: "Fotogerçekçi"
                                checkable: true
                                checked: ZepicaBridge.filterMode === "photorealistic"
                                implicitHeight: 26
                                onClicked: ZepicaBridge.filterMode = "photorealistic"
                            }
                        }

                        ListView {
                            id: historyListView
                            objectName: "zepicaHistoryListView"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: ZepicaTheme.spacingXs
                            clip: true
                            model: ZepicaBridge

                            delegate: Rectangle {
                                required property string recordId
                                required property string prompt
                                required property string profileName
                                required property int imgWidth
                                required property int imgHeight
                                required property var seed
                                required property string status
                                required property string imagePath

                                width: historyListView.width
                                implicitHeight: 46
                                radius: ZepicaTheme.radiusSm
                                color: ZepicaTheme.bgSurfaceSecondary
                                border.width: 1
                                border.color: ZepicaTheme.borderSubtle

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: ZepicaTheme.spacingSm

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text {
                                            Layout.fillWidth: true
                                            text: prompt
                                            textFormat: Text.PlainText
                                            color: ZepicaTheme.textPrimary
                                            font.pixelSize: 12
                                            font.bold: true
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: profileName + " • " + imgWidth + "x" + imgHeight + " • Seed " + seed + " • " + status
                                            textFormat: Text.PlainText
                                            color: ZepicaTheme.textSecondary
                                            font.pixelSize: 10
                                            elide: Text.ElideRight
                                        }
                                    }

                                    ZethropolButton {
                                        text: "Edit"
                                        tone: "tertiary"
                                        implicitHeight: 26
                                        leftPadding: 8
                                        rightPadding: 8
                                        visible: imagePath.length > 0
                                        onClicked: studio.openInDesignerRequested(imagePath)
                                    }

                                    ZethropolButton {
                                        text: "Sil"
                                        tone: "danger"
                                        implicitHeight: 26
                                        leftPadding: 8
                                        rightPadding: 8
                                        onClicked: ZepicaBridge.deleteRecord(recordId)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
