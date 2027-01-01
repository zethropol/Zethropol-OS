import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Plasma5Support
import "TranslatorEngine.js" as Engine

PlasmoidItem {
    id: root

    implicitWidth: 380
    implicitHeight: 340
    Layout.preferredWidth: 380
    Layout.preferredHeight: 340
    Layout.minimumWidth: 320
    Layout.minimumHeight: 290
    switchWidth: 260
    switchHeight: 240

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation
    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    readonly property color themeBg: Kirigami.Theme.backgroundColor
    readonly property color themeAltBg: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeText: Kirigami.Theme.textColor
    readonly property color themeSubtext: Kirigami.Theme.disabledTextColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeBorder: Qt.rgba(themeAccent.r, themeAccent.g, themeAccent.b, 0.35)
    readonly property color themeShadow: Qt.rgba(themeAccent.r, themeAccent.g, themeAccent.b, 0.28)

    readonly property int cardOpacity: Plasmoid.configuration.cardOpacity !== undefined
        ? Plasmoid.configuration.cardOpacity : 92
    readonly property real effectiveOpacity: Math.max(0.20, Math.min(1.0, cardOpacity / 100.0))
    readonly property bool preferLocal: Plasmoid.configuration.preferLocal !== undefined
        ? Plasmoid.configuration.preferLocal : true
    readonly property string localEndpoint: Plasmoid.configuration.localEndpoint !== undefined
        ? Plasmoid.configuration.localEndpoint : "http://127.0.0.1:5000/translate"
    readonly property int localTimeoutMs: Plasmoid.configuration.localTimeoutMs !== undefined
        ? Plasmoid.configuration.localTimeoutMs : 1500

    readonly property var sourceLangModel: Engine.LANGUAGES
    readonly property var targetLangModel: Engine.targetLanguages()

    property string sourceLang: Plasmoid.configuration.defaultSourceLang || "auto"
    property string targetLang: Plasmoid.configuration.defaultTargetLang || "tr"
    property string detectedLang: ""
    property string activeEngine: ""
    property string statusText: "Hazır"
    property bool isTranslating: false
    property bool isSpeaking: false
    property bool copyFeedback: false
    property int requestCounter: 0
    property var ttsEngine: null
    property bool hasRealLocalTts: false

    Plasma5Support.DataSource {
        id: ttsExec
        engine: "executable"
        connectedSources: []
        onNewData: function(sourceName, data) {
            var exitCode = data["exit code"]
            var stderr = (data["stderr"] || "").trim()
            root.isSpeaking = false
            if (exitCode !== 0 && sourceName.indexOf("--stop") === -1) {
                root.statusText = stderr.length > 0 ? ("TTS: " + stderr) : "Sesli okuma başarısız"
            }
            disconnectSource(sourceName)
        }
    }

    function initTts() {
        try {
            var obj = Qt.createQmlObject(
                'import QtTextToSpeech; TextToSpeech { }',
                root,
                "dynamicTts"
            )
            if (obj) {
                var engines = obj.availableEngines ? obj.availableEngines() : []
                var realEngine = ""
                for (var i = 0; i < engines.length; i++) {
                    if (engines[i] && engines[i] !== "mock") {
                        realEngine = engines[i]
                        break
                    }
                }
                if (realEngine.length > 0) {
                    obj.engine = realEngine
                    obj.stateChanged.connect(function() {
                        // TextToSpeech.Speaking === 1
                        root.isSpeaking = (obj.state === 1)
                    })
                    root.ttsEngine = obj
                    root.hasRealLocalTts = true
                } else {
                    obj.destroy()
                }
            }
        } catch (e) {
            root.ttsEngine = null
            root.hasRealLocalTts = false
        }
    }

    function stopSpeaking() {
        if (root.hasRealLocalTts && root.ttsEngine) {
            root.ttsEngine.stop()
        } else {
            ttsExec.connectSource("/usr/bin/zethropol-translator-tts --stop")
        }
        root.isSpeaking = false
    }

    function speakText(text, langCode) {
        var clean = (text || "").trim()
        if (clean.length === 0) return

        if (root.isSpeaking) {
            root.stopSpeaking()
            return
        }

        if (root.hasRealLocalTts && root.ttsEngine) {
            var localeCode = Engine.languageLocale(langCode)
            try {
                root.ttsEngine.locale = Qt.locale(localeCode)
            } catch (e) {}
            root.ttsEngine.say(clean)
            return
        }

        var ttsLang = (langCode && langCode !== "auto") ? String(langCode).replace(/[^a-zA-Z0-9_-]/g, "") : "en"
        if (ttsLang.length === 0) ttsLang = "en"
        var b64 = Qt.btoa(unescape(encodeURIComponent(clean)))
        root.isSpeaking = true
        root.statusText = "Seslendiriliyor..."
        ttsExec.connectSource("/usr/bin/zethropol-translator-tts --lang " + ttsLang + " --text-b64 " + b64)
    }

    function indexOfLang(model, code) {
        for (var i = 0; i < model.length; i++) {
            if (model[i].code === code) return i
        }
        return 0
    }

    function swapLanguages() {
        var currentSource = root.sourceLang
        var currentTarget = root.targetLang
        if (currentSource === "auto") {
            if (root.detectedLang.length > 0 && root.detectedLang !== currentTarget) {
                currentSource = root.detectedLang
            } else {
                currentSource = (currentTarget === "tr") ? "en" : "tr"
            }
        }
        root.sourceLang = currentTarget
        root.targetLang = currentSource
        root.detectedLang = ""
    }

    function engineBadgeLabel() {
        if (root.activeEngine === "local") return "YEREL"
        if (root.activeEngine === "online-google" || root.activeEngine === "online-mymemory") return "ÇEVRİMİÇİ"
        return root.preferLocal ? "HİBRİT" : "ÇEVRİMİÇİ"
    }

    function engineBadgeColor() {
        if (root.activeEngine === "local") return "#2EE59D"
        if (root.activeEngine === "online-google" || root.activeEngine === "online-mymemory") return root.themeAccent
        return root.themeSubtext
    }

    Component.onCompleted: initTts()

    Timer {
        id: copyResetTimer
        interval: 1400
        repeat: false
        onTriggered: root.copyFeedback = false
    }

    TextEdit {
        id: clipboardHelper
        visible: false
    }

    compactRepresentation: MouseArea {
        implicitWidth: 36
        implicitHeight: 36
        onClicked: root.expanded = !root.expanded

        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            radius: 8
            color: Qt.rgba(root.themeBg.r, root.themeBg.g, root.themeBg.b, 0.9)
            border.width: 1
            border.color: root.themeAccent

            Controls.Label {
                anchors.centerIn: parent
                text: "TR"
                color: root.themeAccent
                font.pixelSize: 11
                font.bold: true
            }
        }
    }

    fullRepresentation: Rectangle {
        id: card
        implicitWidth: 380
        implicitHeight: 340
        Layout.preferredWidth: 380
        Layout.preferredHeight: 340
        Layout.minimumWidth: 320
        Layout.minimumHeight: 290
        radius: 14
        color: Qt.rgba(root.themeBg.r, root.themeBg.g, root.themeBg.b, root.effectiveOpacity)
        border.width: 1
        border.color: Qt.rgba(root.themeBorder.r, root.themeBorder.g, root.themeBorder.b, Math.max(0.45, root.effectiveOpacity))

        Rectangle {
            id: cardShadowSrc
            anchors.fill: parent
            radius: parent.radius
            color: card.color
            visible: false
        }
        MultiEffect {
            anchors.fill: parent
            source: cardShadowSrc
            z: -1
            visible: root.effectiveOpacity > 0.2
            shadowEnabled: true
            shadowBlur: 0.7
            shadowVerticalOffset: 4
            shadowColor: root.themeShadow
        }

        function doTranslate() {
            var text = inputArea.text.trim()
            if (text.length === 0) {
                outputArea.text = ""
                root.detectedLang = ""
                root.statusText = "Çevrilecek metin girin"
                return
            }

            root.requestCounter += 1
            var reqId = root.requestCounter
            root.isTranslating = true
            root.statusText = "Çevriliyor..."

            Engine.translateHybrid({
                text: text,
                sourceLang: root.sourceLang,
                targetLang: root.targetLang,
                preferLocal: root.preferLocal,
                localEndpoint: root.localEndpoint,
                localTimeoutMs: root.localTimeoutMs
            }, function(res) {
                if (reqId !== root.requestCounter) return
                root.isTranslating = false
                if (res.ok) {
                    outputArea.text = res.translatedText
                    root.detectedLang = res.detectedLang || ""
                    root.activeEngine = res.engine || ""
                    root.statusText = (res.engine === "local") ? "Yerel motor" : "Çevrimiçi çeviri"
                } else {
                    root.statusText = res.error || "Çeviri başarısız"
                }
            })
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8

            // Üst başlık + motor rozeti
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.Label {
                    text: "ZETHROPOL TERCÜMAN"
                    color: root.themeAccent
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.1
                    Layout.fillWidth: true
                }

                Rectangle {
                    visible: root.sourceLang === "auto" && root.detectedLang.length > 0
                    radius: 6
                    color: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.14)
                    border.width: 1
                    border.color: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.35)
                    implicitWidth: detectedLbl.implicitWidth + 10
                    implicitHeight: 18

                    Controls.Label {
                        id: detectedLbl
                        anchors.centerIn: parent
                        text: Engine.languageLabel(root.detectedLang)
                        color: root.themeText
                        font.pixelSize: 9
                        font.bold: true
                    }
                }

                Rectangle {
                    radius: 6
                    color: Qt.rgba(root.themeText.r, root.themeText.g, root.themeText.b, 0.06)
                    border.width: 1
                    border.color: root.engineBadgeColor()
                    implicitWidth: engineLbl.implicitWidth + 10
                    implicitHeight: 18

                    Controls.Label {
                        id: engineLbl
                        anchors.centerIn: parent
                        text: root.engineBadgeLabel()
                        color: root.engineBadgeColor()
                        font.pixelSize: 9
                        font.bold: true
                    }
                }
            }

            // Dil seçici + hızlı takas
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.ComboBox {
                    id: sourceCombo
                    Layout.fillWidth: true
                    model: root.sourceLangModel
                    textRole: "label"
                    currentIndex: root.indexOfLang(root.sourceLangModel, root.sourceLang)
                    onActivated: function(idx) {
                        root.sourceLang = root.sourceLangModel[idx].code
                        root.detectedLang = ""
                    }
                }

                Controls.ToolButton {
                    text: "⇄"
                    font.pixelSize: 14
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.text: "Dilleri değiştir"
                    onClicked: {
                        var oldOut = outputArea.text
                        root.swapLanguages()
                        if (oldOut.trim().length > 0) {
                            inputArea.text = oldOut
                            outputArea.text = ""
                        }
                    }
                }

                Controls.ComboBox {
                    id: targetCombo
                    Layout.fillWidth: true
                    model: root.targetLangModel
                    textRole: "label"
                    currentIndex: root.indexOfLang(root.targetLangModel, root.targetLang)
                    onActivated: function(idx) {
                        root.targetLang = root.targetLangModel[idx].code
                    }
                }
            }

            // Girdi metin alanı
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 68
                radius: 8
                color: Qt.rgba(root.themeAltBg.r, root.themeAltBg.g, root.themeAltBg.b, 0.85)
                border.width: 1
                border.color: inputArea.activeFocus ? root.themeAccent : root.themeBorder

                Controls.ScrollView {
                    anchors.fill: parent
                    anchors.margins: 4

                    Controls.TextArea {
                        id: inputArea
                        placeholderText: "Metni yazın veya yapıştırın... (Ctrl+Enter)"
                        wrapMode: TextEdit.Wrap
                        color: root.themeText
                        placeholderTextColor: root.themeSubtext
                        font.pixelSize: 12
                        background: null

                        Keys.onPressed: function(event) {
                            if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                                    && (event.modifiers & Qt.ControlModifier)) {
                                card.doTranslate()
                                event.accepted = true
                            }
                        }
                    }
                }
            }

            // Girdi aksiyonları + Çevir butonu
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.ToolButton {
                    text: "Yapıştır"
                    font.pixelSize: 11
                    onClicked: {
                        clipboardHelper.text = ""
                        clipboardHelper.paste()
                        if (clipboardHelper.text.length > 0) {
                            inputArea.text = clipboardHelper.text
                        }
                    }
                }

                Controls.ToolButton {
                    text: "Temizle"
                    font.pixelSize: 11
                    enabled: inputArea.text.length > 0 || outputArea.text.length > 0
                    onClicked: {
                        inputArea.text = ""
                        outputArea.text = ""
                        root.detectedLang = ""
                        root.statusText = "Hazır"
                    }
                }

                Controls.ToolButton {
                    text: "🔊"
                    enabled: inputArea.text.trim().length > 0
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.text: "Kaynak metni sesli oku"
                    onClicked: {
                        var lang = (root.sourceLang === "auto") ? (root.detectedLang || "en") : root.sourceLang
                        root.speakText(inputArea.text, lang)
                    }
                }

                Item { Layout.fillWidth: true }

                Controls.Label {
                    visible: inputArea.text.length > 0
                    text: inputArea.text.length + " krk"
                    color: root.themeSubtext
                    font.pixelSize: 10
                }

                Controls.Button {
                    text: root.isTranslating ? "Çevriliyor..." : "Çevir"
                    enabled: !root.isTranslating && inputArea.text.trim().length > 0
                    onClicked: card.doTranslate()
                }
            }

            // Çıktı metin alanı
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 68
                radius: 8
                color: Qt.rgba(root.themeAltBg.r, root.themeAltBg.g, root.themeAltBg.b, 0.92)
                border.width: 1
                border.color: root.themeBorder

                Controls.ScrollView {
                    anchors.fill: parent
                    anchors.margins: 4

                    Controls.TextArea {
                        id: outputArea
                        readOnly: true
                        placeholderText: "Çeviri burada görünür..."
                        wrapMode: TextEdit.Wrap
                        color: root.themeText
                        placeholderTextColor: root.themeSubtext
                        font.pixelSize: 12
                        background: null
                    }
                }
            }

            // Alt durum + TTS + Kopyala
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.Label {
                    text: root.statusText
                    color: root.themeSubtext
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Controls.ToolButton {
                    text: root.isSpeaking ? "⏹" : "🔊"
                    enabled: outputArea.text.trim().length > 0
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.text: root.isSpeaking ? "Okumayı durdur" : "Çeviriyi sesli oku"
                    onClicked: root.speakText(outputArea.text, root.targetLang)
                }

                Controls.ToolButton {
                    text: root.copyFeedback ? "Kopyalandı ✓" : "Kopyala"
                    font.pixelSize: 11
                    enabled: outputArea.text.trim().length > 0
                    onClicked: {
                        clipboardHelper.text = outputArea.text
                        clipboardHelper.selectAll()
                        clipboardHelper.copy()
                        root.copyFeedback = true
                        copyResetTimer.restart()
                    }
                }
            }
        }
    }
}
