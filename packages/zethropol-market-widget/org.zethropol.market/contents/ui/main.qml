import QtQuick
import QtQuick.Layouts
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
    property bool metalError: false
    property bool cryptoError: false
    property bool loading: false
    property string lastUpdate: ""
    property real lastRefreshMs: 0
    property bool viewVisible: false
    property int pending: 0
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

    function finish() {
        pending--
        if (pending <= 0) {
            loading = false
            lastRefreshMs = Date.now()
            if (!anyError) lastUpdate = Qt.formatTime(new Date(), "hh:mm:ss")
        }
    }

    function refresh() {
        if (loading) return
        loading = true
        pending = 2   // döviz + kripto; döviz başarılıysa +2 metal

        // Döviz: open.er-api.com (anahtarsız)
        getJson("https://open.er-api.com/v6/latest/USD", function(j) {
            var usdTry = j.rates.TRY
            setRate("usd", usdTry)
            setRate("eur", usdTry / j.rates.EUR)
            fxError = false
            metalError = false
            pending += 2
            // Metaller: gold-api.com (anahtarsız); gram = ons / 31.1035 * USDTRY
            getJson("https://api.gold-api.com/price/XAU", function(g) {
                try { setRate("gold", g.price / ozToGram * usdTry) } catch (e) { metalError = true }
                finish()
            }, function() { metalError = true; finish() })
            getJson("https://api.gold-api.com/price/XAG", function(s) {
                try { setRate("silver", s.price / ozToGram * usdTry) } catch (e) { metalError = true }
                finish()
            }, function() { metalError = true; finish() })
            finish()
        }, function() { fxError = true; finish() })

        // Kripto: CoinGecko (anahtarsız)
        getJson("https://api.coingecko.com/api/v3/simple/price?ids=bitcoin,ethereum&vs_currencies=usd,try", function(c) {
            try {
                setRate("btcUsd", c.bitcoin.usd); setRate("btcTry", c.bitcoin.try)
                setRate("ethUsd", c.ethereum.usd); setRate("ethTry", c.ethereum.try)
                cryptoError = false
            } catch (e) { cryptoError = true }
            finish()
        }, function() { cryptoError = true; finish() })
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
        Layout.minimumHeight: 220
        Layout.preferredWidth: 300
        Layout.preferredHeight: 380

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
                Text {
                    text: "ZETHROPOL PİYASA"
                    color: "#00E5FF"; font.bold: true; font.pixelSize: view.unit * 1.05
                    font.letterSpacing: 1.5
                }
                Item { Layout.fillWidth: true }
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
            MarketRow { symbol: "ALTIN"; title: "Gram altın"; unit: view.unit; accent: "#FFD740"
                value: root.fmt(root.rates.gold, 2) + " ₺"; stale: root.metalError || root.fxError }
            MarketRow { symbol: "GÜMÜŞ"; title: "Gram gümüş"; unit: view.unit; accent: "#40C4FF"
                value: root.fmt(root.rates.silver, 2) + " ₺"; stale: root.metalError || root.fxError }
            MarketRow { symbol: "BTC"; title: "Bitcoin"; unit: view.unit; accent: "#8055D9"
                value: root.cryptoMain("btc"); subValue: root.cryptoSub("btc"); stale: root.cryptoError }
            MarketRow { symbol: "ETH"; title: "Ethereum"; unit: view.unit; accent: "#B388FF"
                value: root.cryptoMain("eth"); subValue: root.cryptoSub("eth"); stale: root.cryptoError }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                color: root.anyError ? "#FF8A80" : "#8C9EFF"
                font.pixelSize: view.unit * 0.7
                elide: Text.ElideRight
                text: root.anyError ? "⚠ Yenileme hatası — son değerler (" + root.lastUpdate + ")"
                                    : (root.lastUpdate ? "Güncellendi " + root.lastUpdate : "Yükleniyor…")
            }
        }
    }
}
