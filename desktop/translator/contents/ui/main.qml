import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import "TranslatorEngine.js" as Engine

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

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
    property var mediaPlayer: null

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

        try {
            var player = Qt.createQmlObject(
                'import QtMultimedia; MediaPlayer { audioOutput: AudioOutput { volume: 1.0 } }',
                root,
                "dynamicMediaPlayer"
            )
            if (player) {
                player.playbackStateChanged.connect(function() {
                    // MediaPlayer.PlayingState === 1
                    root.isSpeaking = (player.playbackState === 1)
                })
                player.errorOccurred.connect(function(err, errStr) {
                    root.isSpeaking = false
                    root.statusText = "Sesli okuma hatası: " + (errStr || "oynatılamadı")
                })
                root.mediaPlayer = player
            }
        } catch (e) {
            root.mediaPlayer = null
        }
    }

    function stopSpeaking() {
        if (root.hasRealLocalTts && root.ttsEngine) {
            root.ttsEngine.stop()
        }
        if (root.mediaPlayer) {
            root.mediaPlayer.stop()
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

        if (root.mediaPlayer) {
            var ttsLang = (langCode && langCode !== "auto") ? langCode : "en"
            var snippet = clean.length > 180 ? clean.slice(0, 180) : clean
            var url = "https://translate.google.com/translate_tts?ie=UTF-8&client=tw-ob&tl="
                + encodeURIComponent(ttsLang)
                + "&q=" + encodeURIComponent(snippet)
            root.mediaPlayer.stop()
            root.mediaPlayer.source = url
            root.mediaPlayer.play()
            return
        }

        root.statusText = "TTS motoru bulunamadı (qt6-multimedia veya speech-dispatcher)"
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
        if (root.activeEngine === "online-google" || root.activeEngine === "online-mymemory") return "#00E5FF"
        return "#AEB8C5"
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
            color: Qt.rgba(11 / 255, 19 / 255, 43 / 255, 0.9)
            border.width: 1
            border.color: "#00E5FF"

            Controls.Label {
                anchors.centerIn: parent
                text: "TR"
                color: "#00E5FF"
                font.pixelSize: 11
                font.bold: true
            }
        }
    }

    fullRepresentation: Rectangle {
        id: card
        implicitWidth: 360
        implicitHeight: 310
        Layout.minimumWidth: 300
        Layout.minimumHeight: 250
        radius: 14
        color: Qt.rgba(11 / 255, 19 / 255, 43 / 255, root.effectiveOpacity)
        border.width: 1
        border.color: Qt.rgba(37 / 255, 54 / 255, 83 / 255, Math.max(0.45, root.effectiveOpacity))
        clip: true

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
                    color: "#00E5FF"
                    font.pixelSize: 11
                    font.bold: true
                    font.letterSpacing: 1.1
                    Layout.fillWidth: true
                }

                Rectangle {
                    visible: root.sourceLang === "auto" && root.detectedLang.length > 0
                    radius: 6
                    color: Qt.rgba(0, 229 / 255, 255 / 255, 0.14)
                    border.width: 1
                    border.color: Qt.rgba(0, 229 / 255, 255 / 255, 0.35)
                    implicitWidth: detectedLbl.implicitWidth + 10
                    implicitHeight: 18

                    Controls.Label {
                        id: detectedLbl
                        anchors.centerIn: parent
                        text: Engine.languageLabel(root.detectedLang)
                        color: "#B8F4FF"
                        font.pixelSize: 9
                        font.bold: true
                    }
                }

                Rectangle {
                    radius: 6
                    color: Qt.rgba(255, 255, 255, 0.06)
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
                color: Qt.rgba(18 / 255, 28 / 255, 58 / 255, 0.85)
                border.width: 1
                border.color: inputArea.activeFocus ? "#00E5FF" : Qt.rgba(60 / 255, 84 / 255, 126 / 255, 0.6)

                Controls.ScrollView {
                    anchors.fill: parent
                    anchors.margins: 4

                    Controls.TextArea {
                        id: inputArea
                        placeholderText: "Metni yazın veya yapıştırın... (Ctrl+Enter)"
                        wrapMode: TextEdit.Wrap
                        color: "#EAF2FF"
                        placeholderTextColor: "#7E8FA9"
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
                color: Qt.rgba(14 / 255, 24 / 255, 48 / 255, 0.92)
                border.width: 1
                border.color: Qt.rgba(0, 229 / 255, 255 / 255, 0.28)

                Controls.ScrollView {
                    anchors.fill: parent
                    anchors.margins: 4

                    Controls.TextArea {
                        id: outputArea
                        readOnly: true
                        placeholderText: "Çeviri burada görünür..."
                        wrapMode: TextEdit.Wrap
                        color: "#FFFFFF"
                        placeholderTextColor: "#6A7B95"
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
                    color: "#AEB8C5"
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
