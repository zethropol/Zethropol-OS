import QtQuick
import QtQuick.Controls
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

    signal openModelHubRequested()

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
                ZepicaBridge.selectedModelId,
                "auto",
                studio.allowCpuFallback,
                0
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
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text {
                                            Layout.fillWidth: true
                                            text: "Seçili Model"
                                            textFormat: Text.PlainText
                                            color: ZepicaTheme.textSecondary
                                            font.pixelSize: 11
                                            font.bold: true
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
                                        text: ZepicaBridge.selectedModelId
                                        textFormat: Text.PlainText
                                        color: ZepicaTheme.textPrimary
                                        font.pixelSize: 12
                                        font.bold: true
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

                            ZepicaTextArea {
                                id: promptInput
                                objectName: "zepicaPromptInput"
                                Layout.fillWidth: true
                                Layout.preferredHeight: 84
                                enabled: !ZepicaBridge.busy
                                placeholderText: ZepicaBridge.activeMode === "anime"
                                    ? "Örn: Grafit gökyüzü altında fütüristik şehirde anime kahramanı..."
                                    : "Örn: 85mm lens ile doğal gün ışığında stüdyo portresi..."
                            }

                            Label {
                                text: "Negatif İstem"
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                                font.bold: true
                            }

                            ZepicaField {
                                id: negativeInput
                                objectName: "zepicaNegativeInput"
                                Layout.fillWidth: true
                                enabled: !ZepicaBridge.busy
                                placeholderText: "Örn: bulanık, düşük çözünürlük, filigran..."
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
                        height: 28
                        visible: ZepicaBridge.lastGeneratedSummary.length > 0
                        color: Qt.rgba(0.04, 0.05, 0.07, 0.85)

                        Text {
                            objectName: "zepicaPreviewSummary"
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            verticalAlignment: Text.AlignVCenter
                            text: ZepicaBridge.lastGeneratedSummary
                            textFormat: Text.PlainText
                            color: ZepicaTheme.textPrimary
                            font.pixelSize: 11
                            elide: Text.ElideRight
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
