import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

PlasmoidItem {
    id: root

    // Arka planı kendimiz çiziyoruz (opaklık ayarı için)
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

    readonly property real scaleFactor: Plasmoid.configuration.scalePercent / 100
    readonly property var trLocale: Qt.locale("tr_TR")
    readonly property int refreshIntervalMs: Math.max(10, Plasmoid.configuration.updateInterval) * 1000
    property var rates: ({})   // son geçerli değerler korunur
    property bool fxError: false
    property bool goldError: false
    property bool silverError: false
    property bool btcError: false
    property bool ethError: false
    readonly property bool metalError: goldError || silverError
    readonly property bool cryptoError: btcError || ethError
    property bool loading: false
    property string lastUpdate: ""
    property real lastRefreshMs: 0
    property bool viewVisible: false
    property int pending: 0
    property bool anySuccess: false
    readonly property bool anyError: fxError || metalError || cryptoError
    readonly property real ozToGram: 31.1034768

    function fmt(v, d) {
        if (v === undefined || v === null || isNaN(v)) return "—"
        return Number(v).toLocaleString(trLocale, "f", d)
    }

    function getJson(url, ok, fail) {
        var xhr = new XMLHttpRequest()
        xhr.timeout = 15000
        xhr.onreadystatechange = function() {
            if (xhr.readyState !== XMLHttpRequest.DONE) return
            if (xhr.status === 200) {
                try { ok(JSON.parse(xhr.responseText)); return } catch (e) { }
            }
            fail()
        }
        xhr.ontimeout = fail
        xhr.open("GET", url)
        xhr.send()
    }

    function setRate(k, v) {
        if (typeof v !== "number" || !isFinite(v) || v <= 0) throw new Error("bad value")
        var r = Object.assign({}, rates)
        r[k] = v
        rates = r
    }

    function errorSummary() {
        const failed = []
        if (fxError) failed.push("Döviz")
        if (metalError) failed.push("Metal")
        if (cryptoError) failed.push("Kripto")
        return failed.join(", ")
    }

    function syncCryptoTry(usdTry) {
        if (typeof usdTry !== "number" || !isFinite(usdTry) || usdTry <= 0) return
        if (typeof rates.btcUsd === "number" && isFinite(rates.btcUsd) && rates.btcUsd > 0) {
            setRate("btcTry", rates.btcUsd * usdTry)
        }
        if (typeof rates.ethUsd === "number" && isFinite(rates.ethUsd) && rates.ethUsd > 0) {
            setRate("ethTry", rates.ethUsd * usdTry)
        }
    }

    function finish() {
        pending--
        if (pending <= 0) {
            pending = 0
            loading = false
            lastRefreshMs = Date.now()
            if (anySuccess) lastUpdate = Qt.formatTime(new Date(), "hh:mm:ss")
        }
    }

    function refresh() {
        if (loading) return
        loading = true
        anySuccess = false
        pending = 3   // döviz + BTC + ETH; döviz başarılıysa +2 metal

        // Döviz: open.er-api.com (anahtarsız)
        getJson("https://open.er-api.com/v6/latest/USD", function(j) {
            try {
                const usdTry = j.rates.TRY
                setRate("usd", usdTry)
                setRate("eur", usdTry / j.rates.EUR)
                setRate("gbp", usdTry / j.rates.GBP)
                syncCryptoTry(usdTry)
                fxError = false
                anySuccess = true
                pending += 2
                // Metaller: gold-api.com (anahtarsız); gram = ons / 31.1035 * USDTRY
                getJson("https://api.gold-api.com/price/XAU", function(g) {
                    try {
                        setRate("gold", g.price / ozToGram * usdTry)
                        goldError = false
                        anySuccess = true
                    } catch (e) { goldError = true }
                    finish()
                }, function() { goldError = true; finish() })
                getJson("https://api.gold-api.com/price/XAG", function(s) {
                    try {
                        setRate("silver", s.price / ozToGram * usdTry)
                        silverError = false
                        anySuccess = true
                    } catch (e) { silverError = true }
                    finish()
                }, function() { silverError = true; finish() })
            } catch (e) {
                fxError = true
            }
            finish()
        }, function() { fxError = true; finish() })

        // Kripto: gold-api.com (anahtarsız); TRY karşılığı USD/TRY kuruyla hesaplanır
        getJson("https://api.gold-api.com/price/BTC", function(b) {
            try {
                setRate("btcUsd", b.price)
                if (typeof rates.usd === "number" && isFinite(rates.usd) && rates.usd > 0) {
                    setRate("btcTry", b.price * rates.usd)
                }
                btcError = false
                anySuccess = true
            } catch (e) { btcError = true }
            finish()
        }, function() { btcError = true; finish() })

        getJson("https://api.gold-api.com/price/ETH", function(eData) {
            try {
                setRate("ethUsd", eData.price)
                if (typeof rates.usd === "number" && isFinite(rates.usd) && rates.usd > 0) {
                    setRate("ethTry", eData.price * rates.usd)
                }
                ethError = false
                anySuccess = true
            } catch (e) { ethError = true }
            finish()
        }, function() { ethError = true; finish() })
    }

    function cryptoMain(k) {
        return Plasmoid.configuration.cryptoCurrency === 1
            ? fmt(rates[k + "Try"], 0) + " ₺" : "$" + fmt(rates[k + "Usd"], 0)
    }
    function cryptoSub(k) {
        return Plasmoid.configuration.cryptoCurrency === 2 ? fmt(rates[k + "Try"], 0) + " ₺" : ""
    }

    function refreshIfStale() {
        if (loading) return
        if (lastRefreshMs === 0 || (Date.now() - lastRefreshMs) >= refreshIntervalMs) {
            refresh()
        }
    }

    Timer {
        interval: root.refreshIntervalMs
        running: root.viewVisible
        repeat: true
        onTriggered: root.refresh()
    }

    fullRepresentation: Item {
        id: view
        Layout.minimumWidth: 180
        Layout.minimumHeight: 250
        Layout.preferredWidth: 300
        Layout.preferredHeight: 420

        onVisibleChanged: {
            root.viewVisible = visible
            if (visible) {
                root.refreshIfStale()
            }
        }
        Component.onCompleted: {
            root.viewVisible = visible
            if (visible) {
                root.refreshIfStale()
            }
        }

        // Widget boyutuna duyarlı birim * kullanıcı çarpanı
        readonly property real unit: Math.max(7, Math.min(width / 18, height / 17)) * root.scaleFactor

        Rectangle {
            anchors.fill: parent
            radius: view.unit
            clip: true
            opacity: Plasmoid.configuration.backgroundOpacity / 100
            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.0; color: "#0E173D" }
                GradientStop { position: 0.55; color: "#080E29" }
                GradientStop { position: 1.0; color: "#050818" }
            }
            border.width: 1
            border.color: "#2A448A"

        }

        ColumnLayout {
            anchors { fill: parent; margins: view.unit * 0.7 }
            spacing: view.unit * 0.4

            RowLayout {
                Layout.fillWidth: true
                spacing: view.unit * 0.45
                Text {
                    text: "ZETHROPOL PİYASA"
                    color: "#00E5FF"; font.bold: true; font.pixelSize: view.unit * 1.05
                    font.letterSpacing: 1.5
                }
                Item { Layout.fillWidth: true }
                Rectangle {
                    id: refreshButton
                    Layout.preferredWidth: view.unit * 1.45
                    Layout.preferredHeight: view.unit * 1.45
                    radius: Layout.preferredWidth / 2
                    color: refreshMouse.pressed ? "#1B336B" : (refreshMouse.containsMouse && !root.loading ? "#152857" : "#0D1A3D")
                    border.width: 1
                    border.color: root.loading ? "#FFD54F" : (refreshMouse.containsMouse ? "#00E5FF" : "#29458C")
                    opacity: root.loading ? 0.85 : 1.0

                    Kirigami.Icon {
                        id: refreshIcon
                        anchors.centerIn: parent
                        width: parent.width * 0.65
                        height: width
                        source: "view-refresh"
                        isMask: true
                        color: root.loading ? "#FFD54F" : "#00E5FF"

                        RotationAnimator on rotation {
                            from: 0
                            to: 360
                            duration: 900
                            loops: Animation.Infinite
                            running: view.visible && root.loading
                            onRunningChanged: {
                                if (!running) {
                                    refreshIcon.rotation = 0
                                }
                            }
                        }
                    }

                    MouseArea {
                        id: refreshMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: !root.loading
                        cursorShape: root.loading ? Qt.BusyCursor : Qt.PointingHandCursor
                        onClicked: root.refresh()
                    }
                }
                Rectangle {
                    width: view.unit * 0.7; height: width; radius: width / 2
                    color: root.anyError ? "#FF5252" : (root.loading ? "#FFD54F" : "#00E676")
                    SequentialAnimation on opacity {
                        running: view.visible && root.loading; loops: Animation.Infinite
                        NumberAnimation { to: 0.3; duration: 400 }
                        NumberAnimation { to: 1.0; duration: 400 }
                    }
                }
            }

            MarketRow { symbol: "USD"; title: "Dolar / TRY"; unit: view.unit; accent: "#00E5FF"
                value: root.fmt(root.rates.usd, 4) + " ₺"; stale: root.fxError }
            MarketRow { symbol: "EUR"; title: "Euro / TRY"; unit: view.unit; accent: "#2979FF"
                value: root.fmt(root.rates.eur, 4) + " ₺"; stale: root.fxError }
            MarketRow { symbol: "GBP"; title: "Sterlin / TRY"; unit: view.unit; accent: "#64FFDA"
                value: root.fmt(root.rates.gbp, 4) + " ₺"; stale: root.fxError }
            MarketRow { symbol: "ALTIN"; title: "Gram altın"; unit: view.unit; accent: "#FFD740"
                value: root.fmt(root.rates.gold, 2) + " ₺"; stale: root.goldError || root.fxError }
            MarketRow { symbol: "GÜMÜŞ"; title: "Gram gümüş"; unit: view.unit; accent: "#40C4FF"
                value: root.fmt(root.rates.silver, 2) + " ₺"; stale: root.silverError || root.fxError }
            MarketRow { symbol: "BTC"; title: "Bitcoin"; unit: view.unit; accent: "#8055D9"
                value: root.cryptoMain("btc"); subValue: root.cryptoSub("btc"); stale: root.btcError }
            MarketRow { symbol: "ETH"; title: "Ethereum"; unit: view.unit; accent: "#B388FF"
                value: root.cryptoMain("eth"); subValue: root.cryptoSub("eth"); stale: root.ethError }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                color: root.anyError ? "#FF8A80" : "#8C9EFF"
                font.pixelSize: view.unit * 0.7
                elide: Text.ElideRight
                text: root.anyError
                    ? "⚠ " + root.errorSummary() + " güncellenemedi" + (root.lastUpdate ? " (" + root.lastUpdate + ")" : "")
                    : (root.lastUpdate ? "Güncellendi " + root.lastUpdate : "Yükleniyor…")
            }
        }
    }
}
