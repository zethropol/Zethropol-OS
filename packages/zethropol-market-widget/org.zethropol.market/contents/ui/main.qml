import QtQuick
import QtQuick.Effects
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
    property bool solError: false
    readonly property bool metalError: goldError || silverError
    readonly property bool cryptoError: btcError || ethError || solError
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
        var settled = false
        function doneFail() {
            if (settled) return
            settled = true
            fail()
        }
        xhr.timeout = 12000
        xhr.onreadystatechange = function() {
            if (xhr.readyState !== XMLHttpRequest.DONE || settled) return
            if (xhr.status === 200) {
                try {
                    const parsed = JSON.parse(xhr.responseText)
                    settled = true
                    ok(parsed)
                    return
                } catch (e) { }
            }
            doneFail()
        }
        xhr.ontimeout = doneFail
        xhr.onerror = doneFail
        xhr.open("GET", url)
        xhr.setRequestHeader("Accept", "application/json")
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
        if (typeof rates.solUsd === "number" && isFinite(rates.solUsd) && rates.solUsd > 0) {
            setRate("solTry", rates.solUsd * usdTry)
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
        pending = 4   // döviz + BTC + ETH + SOL; döviz başarılıysa +2 metal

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

        // Solana (SOL): multi-source fallback (CoinGecko -> Kraken -> Binance -> Coinbase)
        fetchSolana()
    }

    function applySolUsd(val) {
        const p = Number(val)
        setRate("solUsd", p)
        if (typeof rates.usd === "number" && isFinite(rates.usd) && rates.usd > 0) {
            setRate("solTry", p * rates.usd)
        }
        solError = false
        anySuccess = true
    }

    function fetchSolana() {
        // 1) Binance public market data mirror (non-geo-blocked, used by Zethropol Live Market)
        getJson("https://data-api.binance.vision/api/v3/ticker/price?symbol=SOLUSDT", function(bn) {
            try {
                if (bn && bn.price) {
                    applySolUsd(bn.price)
                    finish()
                    return
                }
            } catch (e) { }
            fetchSolanaBitstamp()
        }, function() { fetchSolanaBitstamp() })
    }

    function fetchSolanaBitstamp() {
        getJson("https://www.bitstamp.net/api/v2/ticker/solusd/", function(bs) {
            try {
                if (bs && bs.last) {
                    applySolUsd(bs.last)
                    finish()
                    return
                }
            } catch (e) { }
            fetchSolanaCryptoCom()
        }, function() { fetchSolanaCryptoCom() })
    }

    function fetchSolanaCryptoCom() {
        getJson("https://api.crypto.com/exchange/v1/public/get-tickers?instrument_name=SOL_USDT", function(cc) {
            try {
                if (cc && cc.result && cc.result.data && cc.result.data.length > 0 && cc.result.data[0].a) {
                    applySolUsd(cc.result.data[0].a)
                    finish()
                    return
                }
            } catch (e) { }
            solError = true
            finish()
        }, function() { solError = true; finish() })
    }

    function cryptoMain(k) {
        const dec = (k === "sol") ? 2 : 0
        return Plasmoid.configuration.cryptoCurrency === 1
            ? fmt(rates[k + "Try"], dec) + " ₺" : "$" + fmt(rates[k + "Usd"], dec)
    }
    function cryptoSub(k) {
        const dec = (k === "sol") ? 2 : 0
        return Plasmoid.configuration.cryptoCurrency === 2 ? fmt(rates[k + "Try"], dec) + " ₺" : ""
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
        readonly property real unit: Math.max(7, Math.min(width / 18, height / 19)) * root.scaleFactor

        Rectangle {
            anchors.fill: parent
            radius: view.unit
            clip: true
            opacity: Plasmoid.configuration.backgroundOpacity / 100
            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.0; color: Kirigami.Theme.alternateBackgroundColor }
                GradientStop { position: 0.55; color: Kirigami.Theme.backgroundColor }
                GradientStop { position: 1.0; color: Qt.darker(Kirigami.Theme.backgroundColor, 1.12) }
            }
            border.width: 1
            border.color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.45)
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.68
                shadowVerticalOffset: 4
                shadowColor: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.28)
            }
        }

        ColumnLayout {
            anchors { fill: parent; margins: view.unit * 0.7 }
            spacing: view.unit * 0.36

            RowLayout {
                Layout.fillWidth: true
                spacing: view.unit * 0.45
                Text {
                    text: "ZETHROPOL PİYASA"
                    color: Kirigami.Theme.highlightColor; font.bold: true; font.pixelSize: view.unit * 1.05
                    font.letterSpacing: 1.5
                }
                Item { Layout.fillWidth: true }
                Rectangle {
                    id: refreshButton
                    Layout.preferredWidth: view.unit * 1.45
                    Layout.preferredHeight: view.unit * 1.45
                    radius: Layout.preferredWidth / 2
                    color: refreshMouse.pressed ? Kirigami.Theme.backgroundColor : (refreshMouse.containsMouse && !root.loading ? Qt.lighter(Kirigami.Theme.alternateBackgroundColor, 1.18) : Kirigami.Theme.alternateBackgroundColor)
                    border.width: 1
                    border.color: root.loading ? "#FFD54F" : (refreshMouse.containsMouse ? Kirigami.Theme.highlightColor : Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.45))
                    opacity: root.loading ? 0.85 : 1.0

                    Kirigami.Icon {
                        id: refreshIcon
                        anchors.centerIn: parent
                        width: parent.width * 0.65
                        height: width
                        source: "view-refresh"
                        isMask: true
                        color: root.loading ? "#FFD54F" : Kirigami.Theme.highlightColor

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
            MarketRow { symbol: "SOL"; title: "Solana"; unit: view.unit; accent: "#14F195"
                value: root.cryptoMain("sol"); subValue: root.cryptoSub("sol"); stale: root.solError }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                color: root.anyError ? "#FF8A80" : Kirigami.Theme.disabledTextColor
                font.pixelSize: view.unit * 0.7
                elide: Text.ElideRight
                text: root.anyError
                    ? "⚠ " + root.errorSummary() + " güncellenemedi" + (root.lastUpdate ? " (" + root.lastUpdate + ")" : "")
                    : (root.lastUpdate ? "Güncellendi " + root.lastUpdate : "Yükleniyor…")
            }
        }
    }
}
