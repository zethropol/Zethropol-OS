import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import Zethropol.LiveMarket

ApplicationWindow {
    id: win
    width: 1280
    height: 820
    minimumWidth: 960
    minimumHeight: 640
    visible: true
    title: qsTr("Zethropol Canlı Piyasa Değerleri")
    color: MarketTheme.bgPrimary

    property string viewMode: "dashboard"
    property bool showFavoritesPanel: true
    property bool showMoversPanel: true
    property bool showChartPanel: true
    property bool showWatchlistPanel: true
    property int autoRefreshMs: 30000
    property string pendingDeleteKind: ""
    property var pendingDeleteTarget: null
    property string pendingDeleteLabel: ""

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: MarketTheme.gradTop }
            GradientStop { position: 0.5; color: MarketTheme.gradMid }
            GradientStop { position: 1.0; color: MarketTheme.gradBot }
        }
    }

    Shortcut {
        sequences: [StandardKey.Refresh, "F5"]
        onActivated: if (MarketModel) MarketModel.refreshNow()
    }

    Timer {
        interval: Math.max(5000, win.autoRefreshMs)
        running: win.autoRefreshMs > 0
        repeat: true
        onTriggered: if (MarketModel) MarketModel.refreshNow()
    }

    Dialog {
        id: confirmDeleteDialog
        modal: true
        anchors.centerIn: parent
        width: 400
        title: qsTr("Silme Onayı")
        standardButtons: Dialog.Yes | Dialog.No
        Text {
            width: parent.width
            text: qsTr("\"%1\" kaydını silmek istediğinize emin misiniz?").arg(win.pendingDeleteLabel)
            color: MarketTheme.textPrimary
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (!MarketModel) return
            if (win.pendingDeleteKind === "alert") {
                MarketModel.removeAlert(win.pendingDeleteTarget)
            } else if (win.pendingDeleteKind === "portfolio") {
                MarketModel.removePortfolio(win.pendingDeleteTarget)
            } else if (win.pendingDeleteKind === "byok") {
                MarketModel.removeApiKey(win.pendingDeleteTarget)
            }
            win.pendingDeleteKind = ""
            win.pendingDeleteTarget = null
            win.pendingDeleteLabel = ""
        }
    }

    function persistLayout() {
        if (!MarketModel) return
        MarketModel.saveDashboardLayout(JSON.stringify({
            showFavoritesPanel: showFavoritesPanel,
            showMoversPanel: showMoversPanel,
            showChartPanel: showChartPanel,
            showWatchlistPanel: showWatchlistPanel
        }))
    }

    Component.onCompleted: {
        if (MarketModel) {
            var raw = MarketModel.loadDashboardLayout()
            if (raw && raw.length > 0) {
                try {
                    var obj = JSON.parse(raw)
                    if (obj.showFavoritesPanel !== undefined) showFavoritesPanel = obj.showFavoritesPanel
                    if (obj.showMoversPanel !== undefined) showMoversPanel = obj.showMoversPanel
                    if (obj.showChartPanel !== undefined) showChartPanel = obj.showChartPanel
                    if (obj.showWatchlistPanel !== undefined) showWatchlistPanel = obj.showWatchlistPanel
                } catch (e) {}
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Terminal Header Bar — ALWAYS a single horizontal row at 960px, 1280px, and 1920px
        Rectangle {
            id: topHeaderBar
            readonly property bool compactMode: win.width < 1260
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            color: MarketTheme.bgSecondary
            border.color: MarketTheme.panelBorder
            border.width: 1
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.7
                shadowVerticalOffset: 4
                shadowColor: MarketTheme.neonShadow
            }

            RowLayout {
                id: headerRow
                anchors.fill: parent
                anchors.leftMargin: topHeaderBar.compactMode ? 10 : 14
                anchors.rightMargin: topHeaderBar.compactMode ? 10 : 14
                spacing: topHeaderBar.compactMode ? 6 : 10

                Image {
                    source: "qrc:/live-market/data/zethropol-live-market.png"
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                ColumnLayout {
                    spacing: 1
                    Layout.fillWidth: true
                    Layout.minimumWidth: 110
                    Text {
                        text: qsTr("Zethropol Canlı Piyasa Değerleri")
                        color: MarketTheme.textPrimary
                        font.pixelSize: topHeaderBar.compactMode ? 13 : 14
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: qsTr("Kaynak: %1 • %2 • %3 ms%4")
                                  .arg(MarketModel ? MarketModel.activeProvider.toUpperCase() : "-")
                                  .arg(MarketModel ? MarketModel.lastUpdatedText : "-")
                                  .arg(MarketModel ? MarketModel.lastLatencyMs : 0)
                                  .arg(MarketModel && MarketModel.lastError.length > 0 ? (" • " + MarketModel.lastError) : "")
                        color: MarketModel && MarketModel.lastError.length > 0 ? MarketTheme.warning : MarketTheme.textMuted
                        font.pixelSize: 10
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                Rectangle {
                    color: MarketModel && MarketModel.lastError.length > 0 ? "#472B1F" : (MarketModel && MarketModel.totalCount > 0 ? "#12363A" : "#222A3A")
                    border.color: MarketModel && MarketModel.lastError.length > 0 ? MarketTheme.warning : (MarketModel && MarketModel.totalCount > 0 ? MarketTheme.cyan : MarketTheme.textMuted)
                    border.width: 1
                    radius: 5
                    Layout.preferredWidth: statusLbl.implicitWidth + 12
                    Layout.preferredHeight: 22
                    Text {
                        id: statusLbl
                        anchors.centerIn: parent
                        text: MarketModel ? MarketModel.providerStatusLabel : qsTr("BEKLEMEDE")
                        color: MarketModel && MarketModel.lastError.length > 0 ? MarketTheme.warning : MarketTheme.cyan
                        font.pixelSize: 10
                        font.bold: true
                    }
                }

                ComboBox {
                    id: themeSelector
                    objectName: "themeSelector"
                    Layout.preferredWidth: topHeaderBar.compactMode ? 96 : 114
                    Layout.preferredHeight: 30
                    font.pixelSize: topHeaderBar.compactMode ? 10 : 11
                    model: ["Neon Navy", "Amber Night", "Slate Mist"]
                    currentIndex: Math.max(0, model.indexOf(MarketTheme.themeName))
                    onActivated: MarketTheme.themeName = currentText
                }

                ComboBox {
                    id: providerSelector
                    objectName: "providerSelector"
                    Layout.preferredWidth: topHeaderBar.compactMode ? 115 : 148
                    Layout.preferredHeight: 30
                    font.pixelSize: topHeaderBar.compactMode ? 11 : 12
                    model: MarketModel ? MarketModel.providersList : []
                    textRole: "name"
                    onActivated: function(idx) {
                        if (MarketModel && idx >= 0 && idx < MarketModel.providersList.length) {
                            MarketModel.switchProvider(MarketModel.providersList[idx].id)
                        }
                    }
                }

                RowLayout {
                    id: navButtonsRow
                    spacing: topHeaderBar.compactMode ? 4 : 6

                    Button {
                        objectName: "navDashboardButton"
                        text: qsTr("Dashboard")
                        font.pixelSize: topHeaderBar.compactMode ? 11 : 12
                        leftPadding: topHeaderBar.compactMode ? 6 : 10
                        rightPadding: topHeaderBar.compactMode ? 6 : 10
                        Layout.preferredWidth: contentItem.implicitWidth + leftPadding + rightPadding
                        Layout.preferredHeight: 30
                        onClicked: win.viewMode = "dashboard"
                    }
                    Button {
                        objectName: "navNewsButton"
                        text: qsTr("Haberler")
                        font.pixelSize: topHeaderBar.compactMode ? 11 : 12
                        leftPadding: topHeaderBar.compactMode ? 6 : 10
                        rightPadding: topHeaderBar.compactMode ? 6 : 10
                        Layout.preferredWidth: contentItem.implicitWidth + leftPadding + rightPadding
                        Layout.preferredHeight: 30
                        onClicked: win.viewMode = "news"
                    }
                    Button {
                        objectName: "navCalendarButton"
                        text: qsTr("Takvim")
                        font.pixelSize: topHeaderBar.compactMode ? 11 : 12
                        leftPadding: topHeaderBar.compactMode ? 6 : 10
                        rightPadding: topHeaderBar.compactMode ? 6 : 10
                        Layout.preferredWidth: contentItem.implicitWidth + leftPadding + rightPadding
                        Layout.preferredHeight: 30
                        onClicked: win.viewMode = "calendar"
                    }
                    Button {
                        objectName: "navAlertsButton"
                        text: qsTr("Alarmlar")
                        font.pixelSize: topHeaderBar.compactMode ? 11 : 12
                        leftPadding: topHeaderBar.compactMode ? 6 : 10
                        rightPadding: topHeaderBar.compactMode ? 6 : 10
                        Layout.preferredWidth: contentItem.implicitWidth + leftPadding + rightPadding
                        Layout.preferredHeight: 30
                        onClicked: win.viewMode = "alerts"
                    }
                    Button {
                        objectName: "navPortfolioButton"
                        text: qsTr("Portföy")
                        font.pixelSize: topHeaderBar.compactMode ? 11 : 12
                        leftPadding: topHeaderBar.compactMode ? 6 : 10
                        rightPadding: topHeaderBar.compactMode ? 6 : 10
                        Layout.preferredWidth: contentItem.implicitWidth + leftPadding + rightPadding
                        Layout.preferredHeight: 30
                        onClicked: win.viewMode = "portfolio"
                    }
                    Button {
                        objectName: "navDiagnosticsButton"
                        text: qsTr("Tanılama")
                        font.pixelSize: topHeaderBar.compactMode ? 11 : 12
                        leftPadding: topHeaderBar.compactMode ? 6 : 10
                        rightPadding: topHeaderBar.compactMode ? 6 : 10
                        Layout.preferredWidth: contentItem.implicitWidth + leftPadding + rightPadding
                        Layout.preferredHeight: 30
                        onClicked: win.viewMode = "diagnostics"
                    }
                    Button {
                        objectName: "navSettingsButton"
                        text: topHeaderBar.compactMode ? qsTr("Ayarlar") : qsTr("BYOK / Ayarlar")
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("BYOK API Anahtarları ve Uygulama Ayarları")
                        font.pixelSize: topHeaderBar.compactMode ? 11 : 12
                        leftPadding: topHeaderBar.compactMode ? 6 : 10
                        rightPadding: topHeaderBar.compactMode ? 6 : 10
                        Layout.preferredWidth: contentItem.implicitWidth + leftPadding + rightPadding
                        Layout.preferredHeight: 30
                        onClicked: win.viewMode = "settings"
                    }
                    Button {
                        objectName: "refreshButton"
                        text: qsTr("Yenile")
                        font.pixelSize: topHeaderBar.compactMode ? 11 : 12
                        leftPadding: topHeaderBar.compactMode ? 6 : 10
                        rightPadding: topHeaderBar.compactMode ? 6 : 10
                        Layout.preferredWidth: contentItem.implicitWidth + leftPadding + rightPadding
                        Layout.preferredHeight: 30
                        onClicked: if (MarketModel) MarketModel.refresh()
                    }
                }
            }
        }

        // Main Workspace
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Left Category Navigation Sidebar
            Rectangle {
                Layout.preferredWidth: 200
                Layout.fillHeight: true
                color: MarketTheme.bgSecondary
                border.color: MarketTheme.panelBorder
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 6

                    Text {
                        text: qsTr("PİYASA KATEGORİLERİ")
                        color: MarketTheme.textMuted
                        font.pixelSize: 10
                        font.bold: true
                        Layout.bottomMargin: 4
                    }

                    Repeater {
                        id: categoryRepeater
                        model: [
                            { id: "all", label: "Tümü (Dashboard)" },
                            { id: "crypto", label: "Kripto" },
                            { id: "forex", label: "Döviz (FX)" },
                            { id: "metals", label: "Değerli Metaller" },
                            { id: "bist", label: "BIST" },
                            { id: "us", label: "ABD (NASDAQ/NYSE)" },
                            { id: "eu", label: "Avrupa" },
                            { id: "asia", label: "Asya" },
                            { id: "indices", label: "Endeksler" },
                            { id: "energy", label: "Enerji" },
                            { id: "agriculture", label: "Tarım" },
                            { id: "economic", label: "Ekonomik Göstergeler" }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            objectName: "sidebarCategory_" + modelData.id
                            readonly property bool active: (modelData.id === "economic" && win.viewMode === "calendar")
                                || (win.viewMode === "dashboard" && MarketModel && MarketModel.selectedCategory === modelData.id)
                            Layout.fillWidth: true
                            Layout.preferredHeight: 30
                            radius: 6
                            color: active ? "#172A54" : (catMouse.containsMouse ? "#111D3E" : "transparent")
                            border.color: active ? MarketTheme.cyan : "transparent"
                            border.width: active ? 1 : 0

                            function activateCategory() {
                                if (!MarketModel) return
                                MarketModel.selectedCategory = modelData.id
                                if (modelData.id === "economic") {
                                    win.viewMode = "calendar"
                                } else {
                                    win.viewMode = "dashboard"
                                    if (MarketModel.totalCount > 0) {
                                        var firstIdx = MarketModel.index(0, 0)
                                        var sym = MarketModel.data(firstIdx, 257) // SymbolRole = Qt::UserRole + 1
                                        if (sym && sym.length > 0)
                                            MarketModel.selectSymbol(sym)
                                    }
                                }
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.leftMargin: 10
                                text: modelData.label
                                color: active ? MarketTheme.cyan : MarketTheme.textPrimary
                                font.pixelSize: 12
                                font.bold: active
                            }

                            MouseArea {
                                id: catMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: parent.activateCategory()
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    // Market Open/Closed Sessions Panel
                    DashboardPanel {
                        id: marketStatusPanel
                        objectName: "marketStatusPanel"
                        title: qsTr("Piyasa Durumu")
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(Math.max(120, sessionCol.implicitHeight + 52), 230)

                        Flickable {
                            id: sessionFlickable
                            objectName: "marketStatusFlickable"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            contentWidth: width
                            contentHeight: sessionCol.implicitHeight
                            boundsBehavior: Flickable.StopAtBounds

                            ColumnLayout {
                                id: sessionCol
                                width: sessionFlickable.width
                                spacing: 6

                                Repeater {
                                    model: MarketModel ? MarketModel.marketSessions : []
                                    delegate: ColumnLayout {
                                        required property var modelData
                                        objectName: "marketSessionItem"
                                        Layout.fillWidth: true
                                        spacing: 2

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Rectangle {
                                                width: 8; height: 8; radius: 4
                                                color: modelData.open ? MarketTheme.cyan : MarketTheme.textMuted
                                            }
                                            Text {
                                                text: modelData.name
                                                color: MarketTheme.textPrimary
                                                font.pixelSize: 11
                                                font.bold: true
                                                Layout.fillWidth: true
                                                elide: Text.ElideRight
                                            }
                                        }
                                        Text {
                                            text: modelData.detail
                                            color: modelData.open ? MarketTheme.cyan : MarketTheme.textMuted
                                            font.pixelSize: 10
                                            Layout.fillWidth: true
                                            Layout.leftMargin: 14
                                            wrapMode: Text.WordWrap
                                            maximumLineCount: 2
                                            elide: Text.ElideRight
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Right Dashboard Content
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                ColumnLayout {
                    width: win.width - 224
                    anchors.margins: 12
                    x: 12
                    y: 12
                    spacing: 12

                    // Top Summary Row: Favorites, Gainers, Losers
                    RowLayout {
                        visible: win.viewMode === "dashboard"
                        Layout.fillWidth: true
                        spacing: 8
                        Text { text: qsTr("Paneller:"); color: MarketTheme.textMuted; font.pixelSize: 11 }
                        CheckBox { text: qsTr("Favoriler"); checked: win.showFavoritesPanel; onToggled: { win.showFavoritesPanel = checked; win.persistLayout() } }
                        CheckBox { text: qsTr("Yükselen/Düşen"); checked: win.showMoversPanel; onToggled: { win.showMoversPanel = checked; win.persistLayout() } }
                        CheckBox { text: qsTr("Grafik"); checked: win.showChartPanel; onToggled: { win.showChartPanel = checked; win.persistLayout() } }
                        CheckBox { text: qsTr("İzleme Listesi"); checked: win.showWatchlistPanel; onToggled: { win.showWatchlistPanel = checked; win.persistLayout() } }
                    }

                    RowLayout {
                        visible: win.viewMode === "dashboard" && (win.showFavoritesPanel || win.showMoversPanel)
                        Layout.fillWidth: true
                        spacing: 12

                        DashboardPanel {
                            visible: win.showFavoritesPanel
                            title: qsTr("Favori Varlıklar")
                            badgeText: MarketModel && MarketModel.lastError.length > 0 ? qsTr("SAĞLAYICI HATASI") : (MarketModel && MarketModel.totalCount > 0 ? qsTr("CANLI") : qsTr("BEKLEMEDE"))
                            Layout.fillWidth: true
                            Layout.preferredHeight: 160

                            Repeater {
                                model: MarketModel ? MarketModel.favorites : []
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Text {
                                        text: modelData.symbol
                                        color: MarketTheme.cyan
                                        font.pixelSize: 12
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: Number(modelData.price).toFixed(2) + " " + modelData.currency
                                        color: MarketTheme.textPrimary
                                        font.pixelSize: 12
                                    }
                                    Text {
                                        text: (modelData.changePercent >= 0 ? "+" : "") + Number(modelData.changePercent).toFixed(2) + "%"
                                        color: modelData.changePercent >= 0 ? MarketTheme.positive : MarketTheme.negative
                                        font.pixelSize: 11
                                    }
                                }
                            }
                        }

                        DashboardPanel {
                            visible: win.showMoversPanel
                            title: qsTr("Yükselenler")
                            badgeText: "TOP"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 160

                            Repeater {
                                model: MarketModel ? MarketModel.gainers : []
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Text {
                                        text: modelData.symbol
                                        color: MarketTheme.textPrimary
                                        font.pixelSize: 12
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: "+" + Number(modelData.changePercent).toFixed(2) + "%"
                                        color: MarketTheme.positive
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                }
                            }
                        }

                        DashboardPanel {
                            visible: win.showMoversPanel
                            title: qsTr("Düşenler")
                            badgeText: "LOW"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 160

                            Repeater {
                                model: MarketModel ? MarketModel.losers : []
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Text {
                                        text: modelData.symbol
                                        color: MarketTheme.textPrimary
                                        font.pixelSize: 12
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: Number(modelData.changePercent).toFixed(2) + "%"
                                        color: MarketTheme.negative
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                }
                            }
                        }
                    }

                    // Financial OHLC Chart Panel + Controls
                    DashboardPanel {
                        visible: win.viewMode === "dashboard" && win.showChartPanel
                        title: qsTr("Finansal Grafik ve Teknik Analiz")
                        badgeText: MarketModel && MarketModel.lastError.length > 0 ? qsTr("SAĞLAYICI HATASI") : (MarketModel && MarketModel.totalCount > 0 ? qsTr("CANLI") : qsTr("BEKLEMEDE"))
                        Layout.fillWidth: true
                        Layout.preferredHeight: 330

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            ComboBox { id: chartTypeBox; model: ["candlestick", "line", "area"]; Layout.preferredWidth: 115 }
                            ComboBox {
                                id: intervalBox
                                model: ["15m", "1h", "1d"]
                                currentIndex: 1
                                Layout.preferredWidth: 72
                                onActivated: if (MarketModel) MarketModel.selectSymbolWithInterval(MarketModel.activeSymbol, currentText)
                            }
                            CheckBox { id: chkSma; text: "SMA"; checked: true }
                            CheckBox { id: chkEma; text: "EMA"; checked: false }
                            CheckBox { id: chkBb; text: "BB"; checked: false }
                            CheckBox { id: chkSr; text: "S/R"; checked: false }
                            ComboBox { id: subPanelBox; model: ["none", "rsi", "macd"]; Layout.preferredWidth: 85 }
                            Item { Layout.fillWidth: true }
                            Button { text: qsTr("Sıfırla"); onClicked: mainChart.resetPan() }
                        }

                        FinancialChartItem {
                            id: mainChart
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            symbol: MarketModel ? MarketModel.activeSymbol : "BTCUSDT"
                            chartType: chartTypeBox.currentText
                            demoMode: false
                            showSma: chkSma.checked
                            showEma: chkEma.checked
                            showBollinger: chkBb.checked
                            showSupportResistance: chkSr.checked
                            subPanelMode: subPanelBox.currentText
                            candles: MarketModel ? MarketModel.activeCandlesVariant : []
                        }
                    }

                    // Varlık Detay Merkezi
                    DashboardPanel {
                        visible: win.viewMode === "dashboard" && MarketModel && MarketModel.activeAssetDetail.symbol !== undefined
                        title: qsTr("Varlık Detay Merkezi: %1").arg(MarketModel && MarketModel.activeAssetDetail.symbol ? MarketModel.activeAssetDetail.symbol : "-")
                        badgeText: MarketModel && MarketModel.activeAssetDetail.providerId ? MarketModel.activeAssetDetail.providerId.toUpperCase() : ""
                        Layout.fillWidth: true
                        Layout.preferredHeight: 110

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16
                            Text {
                                text: MarketModel && MarketModel.activeAssetDetail.price !== undefined
                                      ? (Number(MarketModel.activeAssetDetail.price).toFixed(2) + " " + MarketModel.activeAssetDetail.currency)
                                      : "-"
                                color: MarketTheme.cyan
                                font.pixelSize: 18
                                font.bold: true
                            }
                            Text {
                                text: MarketModel && MarketModel.activeAssetDetail.high24h !== undefined
                                      ? qsTr("24s Y/D: %1 / %2  •  Hacim: %3  •  Zaman: %4")
                                            .arg(Number(MarketModel.activeAssetDetail.high24h).toFixed(2))
                                            .arg(Number(MarketModel.activeAssetDetail.low24h).toFixed(2))
                                            .arg(Number(MarketModel.activeAssetDetail.volume24h).toFixed(0))
                                            .arg(MarketModel.activeAssetDetail.timestamp)
                                      : ""
                                color: MarketTheme.textMuted
                                font.pixelSize: 11
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Button {
                                text: qsTr("Favori")
                                onClicked: if (MarketModel && MarketModel.activeAssetDetail.symbol) MarketModel.toggleFavorite(MarketModel.activeAssetDetail.symbol)
                            }
                            Button {
                                text: qsTr("Alarm Kur")
                                onClicked: {
                                    if (MarketModel && MarketModel.activeAssetDetail.symbol) {
                                        alertSym.text = MarketModel.activeAssetDetail.symbol
                                        win.viewMode = "alerts"
                                    }
                                }
                            }
                        }
                    }

                    // Watchlist / All Assets Table Panel with Search
                    DashboardPanel {
                        visible: win.viewMode === "dashboard" && win.showWatchlistPanel
                        title: qsTr("Piyasa İzleme Listesi (%1)").arg(MarketModel ? MarketModel.totalCount : 0)
                        badgeText: MarketModel && MarketModel.totalCount > 0 ? qsTr("CANLI") : qsTr("BEKLEMEDE")
                        Layout.fillWidth: true
                        Layout.preferredHeight: 280

                        TextField {
                            Layout.fillWidth: true
                            placeholderText: qsTr("Sembol, varlık adı veya kategori ara (örn. BTC, Altın, forex)…")
                            onTextChanged: if (MarketModel) MarketModel.searchQuery = text
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 4
                            model: MarketModel
                            delegate: Rectangle {
                                required property string symbol
                                required property string name
                                required property string category
                                required property string currency
                                required property double price
                                required property double changePercent
                                required property bool isFavorite
                                required property bool isDemo
                                required property bool hasPrice
                                required property string statusLabel

                                width: ListView.view.width
                                height: 36
                                radius: 6
                                color: "#0B132B"
                                border.color: "#1B2B52"
                                border.width: 1

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 10

                                    Text {
                                        text: isFavorite ? "★" : "☆"
                                        color: isFavorite ? MarketTheme.cyan : MarketTheme.textMuted
                                        font.pixelSize: 14
                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: if (MarketModel) MarketModel.toggleFavorite(symbol)
                                        }
                                    }
                                    Text {
                                        text: symbol
                                        color: MarketTheme.cyan
                                        font.pixelSize: 12
                                        font.bold: true
                                        Layout.preferredWidth: 90
                                    }
                                    Text {
                                        text: name
                                        color: MarketTheme.textPrimary
                                        font.pixelSize: 12
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: category.toUpperCase()
                                        color: MarketTheme.textMuted
                                        font.pixelSize: 10
                                        Layout.preferredWidth: 64
                                    }
                                    Text {
                                        text: hasPrice ? (Number(price).toFixed(2) + " " + currency) : statusLabel
                                        color: hasPrice ? MarketTheme.textPrimary : MarketTheme.warning
                                        font.pixelSize: hasPrice ? 12 : 10
                                        font.bold: true
                                        horizontalAlignment: Text.AlignRight
                                        Layout.preferredWidth: 120
                                    }
                                    Text {
                                        text: hasPrice ? ((changePercent >= 0 ? "+" : "") + Number(changePercent).toFixed(2) + "%") : "-"
                                        color: hasPrice ? (changePercent >= 0 ? MarketTheme.positive : MarketTheme.negative) : MarketTheme.textMuted
                                        font.pixelSize: 12
                                        horizontalAlignment: Text.AlignRight
                                        Layout.preferredWidth: 72
                                    }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    anchors.leftMargin: 28
                                    onClicked: if (MarketModel) MarketModel.selectSymbol(symbol)
                                }
                            }
                        }
                    }

                    // News Center View
                    DashboardPanel {
                        id: newsCenterPanel
                        objectName: "newsCenterPanel"
                        visible: win.viewMode === "news"
                        title: qsTr("Finansal Haber Merkezi")
                        badgeText: "CANLI RSS (AA + ECB)"
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.max(460, win.height - 110)

                        RowLayout {
                            id: newsFilterRow
                            objectName: "newsFilterRow"
                            Layout.fillWidth: true
                            spacing: 8
                            ComboBox { id: newsLangBox; objectName: "newsLangBox"; model: ["all", "tr", "en"]; Layout.preferredWidth: 90; onActivated: if (MarketModel) MarketModel.setNewsFilter(newsLangBox.currentText, newsCountryBox.currentText, newsImpBox.currentText) }
                            ComboBox { id: newsCountryBox; objectName: "newsCountryBox"; model: ["all", "TR", "US", "EU", "GLOBAL"]; Layout.preferredWidth: 110; onActivated: if (MarketModel) MarketModel.setNewsFilter(newsLangBox.currentText, newsCountryBox.currentText, newsImpBox.currentText) }
                            ComboBox { id: newsImpBox; objectName: "newsImpBox"; model: ["all", "high", "medium", "low"]; Layout.preferredWidth: 100; onActivated: if (MarketModel) MarketModel.setNewsFilter(newsLangBox.currentText, newsCountryBox.currentText, newsImpBox.currentText) }
                            Item { Layout.fillWidth: true }
                        }

                        ListView {
                            id: newsListView
                            objectName: "newsListView"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 8
                            boundsBehavior: Flickable.StopAtBounds
                            model: MarketModel ? MarketModel.newsList : []
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                required property var modelData
                                objectName: "newsCardItem"
                                width: newsListView.width
                                implicitHeight: newsCardCol.implicitHeight + 16
                                height: implicitHeight
                                radius: 6
                                color: "#0D1836"
                                border.width: 1
                                border.color: MarketTheme.panelBorder

                                ColumnLayout {
                                    id: newsCardCol
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.margins: 8
                                    spacing: 4

                                    Text {
                                        objectName: "newsCardTitle"
                                        text: "[" + modelData.language.toUpperCase() + "/" + modelData.country + "] " + modelData.title
                                        color: MarketTheme.cyan
                                        font.bold: true
                                        font.pixelSize: 13
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                    }
                                    Text {
                                        objectName: "newsCardSummary"
                                        visible: modelData.summary && modelData.summary.length > 0
                                        text: modelData.summary
                                        color: MarketTheme.textPrimary
                                        font.pixelSize: 11
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                    }
                                    Text {
                                        objectName: "newsCardMeta"
                                        text: modelData.source + "  •  " + modelData.published
                                        color: MarketTheme.textMuted
                                        font.pixelSize: 10
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                        }
                    }

                    // Economic Calendar View
                    DashboardPanel {
                        visible: win.viewMode === "calendar"
                        title: qsTr("Ekonomik Takvim ve Resmî Göstergeler")
                        badgeText: MarketModel && MarketModel.calendarList.length > 0 ? qsTr("CANLI RESMÎ TAKVİM") : qsTr("BEKLENİYOR / ÇEVRİMDIŞI")
                        Layout.fillWidth: true
                        Layout.preferredHeight: 460

                        RowLayout {
                            Layout.fillWidth: true
                            ComboBox { id: calCountryBox; model: ["all", "TR", "US", "EU"]; Layout.preferredWidth: 100; onActivated: if (MarketModel) MarketModel.setCalendarFilter(calCountryBox.currentText, calImpBox.currentText) }
                            ComboBox { id: calImpBox; model: ["all", "high", "medium", "low"]; Layout.preferredWidth: 100; onActivated: if (MarketModel) MarketModel.setCalendarFilter(calCountryBox.currentText, calImpBox.currentText) }
                        }
                        Text {
                            visible: !MarketModel || MarketModel.calendarList.length === 0
                            text: qsTr("Canlı resmî takvim verisi bekleniyor veya çevrimdışı (sahte DEMO olay üretilmez).")
                            color: MarketTheme.textMuted
                            font.pixelSize: 12
                        }
                        Repeater {
                            model: MarketModel ? MarketModel.calendarList : []
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Text { text: "[" + modelData.country + "/" + (modelData.currency || "-") + "] " + modelData.title + " — " + modelData.source + " (" + modelData.scheduled + ")"; color: MarketTheme.textPrimary; Layout.fillWidth: true; elide: Text.ElideRight }
                                Text { text: qsTr("Ö:%1 B:%2 G:%3").arg(modelData.previous || "-").arg(modelData.forecast || "-").arg(modelData.actual || "-"); color: modelData.isReleased ? MarketTheme.cyan : MarketTheme.warning; font.pixelSize: 11 }
                            }
                        }
                        Text {
                            visible: MarketModel && MarketModel.economicIndicatorsList.length > 0
                            text: qsTr("Resmî Ekonomik ve Enerji İstatistikleri (Günlük/Dönemsel)")
                            color: MarketTheme.cyan
                            font.pixelSize: 12
                            font.bold: true
                        }
                        Repeater {
                            model: MarketModel ? MarketModel.economicIndicatorsList : []
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Text { text: "[" + modelData.country + "] " + modelData.name + " (" + modelData.source + ")"; color: MarketTheme.textPrimary; Layout.fillWidth: true; elide: Text.ElideRight }
                                Text { text: Number(modelData.value).toFixed(2) + " " + modelData.unit + " • " + modelData.releaseDate; color: MarketTheme.cyan; font.pixelSize: 11 }
                            }
                        }
                    }

                    // Diagnostics View (Stage 8.24: Live per-symbol pipeline diagnostics + secret-free export)
                    DashboardPanel {
                        visible: win.viewMode === "diagnostics"
                        title: qsTr("Canlı Veri Tanılama (Sembol Bazlı)")
                        badgeText: MarketModel ? (MarketModel.symbolDiagnosticsList.length + qsTr(" SEMBOL")) : "0"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 460

                        RowLayout {
                            Layout.fillWidth: true
                            Button {
                                text: qsTr("Raporu Dışa Aktar (JSON)")
                                onClicked: {
                                    if (MarketModel) {
                                        var savedPath = MarketModel.exportDiagnosticsReportJson("")
                                        diagExportLbl.text = savedPath.length > 0 ? (qsTr("Kaydedildi: ") + savedPath) : qsTr("Dışa aktarma başarısız.")
                                    }
                                }
                            }
                            Text {
                                id: diagExportLbl
                                text: qsTr("API anahtarları dışa aktarılan rapora yazılmaz.")
                                color: MarketTheme.textMuted
                                font.pixelSize: 11
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                        }
                        Repeater {
                            model: MarketModel ? MarketModel.symbolDiagnosticsList : []
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Text { text: modelData.symbol + " [" + (modelData.providerId || "-") + "]"; color: MarketTheme.cyan; font.bold: true; Layout.preferredWidth: 160; elide: Text.ElideRight }
                                Text { text: "HTTP:" + modelData.httpStatus + " | Fiyat:" + (modelData.parsedPrice > 0 ? Number(modelData.parsedPrice).toFixed(2) : "-") + " | SQLite:" + (modelData.savedToSqlite ? "OK" : "-"); color: MarketTheme.textPrimary; font.pixelSize: 11; Layout.preferredWidth: 260 }
                                Text { text: modelData.apiError.length > 0 ? modelData.apiError : qsTr("OK"); color: modelData.apiError.length > 0 ? MarketTheme.warning : MarketTheme.positive; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight }
                            }
                        }
                    }

                    // Alerts View
                    DashboardPanel {
                        visible: win.viewMode === "alerts"
                        title: qsTr("Fiyat Alarmları (KF6::Notifications)")
                        Layout.fillWidth: true
                        Layout.preferredHeight: 360

                        RowLayout {
                            Layout.fillWidth: true
                            TextField { id: alertSym; placeholderText: "Sembol (BTCUSDT)"; Layout.preferredWidth: 140 }
                            ComboBox { id: alertCond; model: ["above", "below", "pct_change"]; Layout.preferredWidth: 130 }
                            TextField { id: alertThr; placeholderText: "Eşik (95000)"; Layout.preferredWidth: 120 }
                            Button {
                                text: qsTr("Alarm Ekle")
                                onClicked: {
                                    if (MarketModel && alertSym.text.length > 0 && Number(alertThr.text) > 0) {
                                        MarketModel.addAlert(alertSym.text, alertCond.currentText, Number(alertThr.text))
                                        alertSym.text = ""; alertThr.text = ""
                                    }
                                }
                            }
                        }
                        Repeater {
                            model: MarketModel ? MarketModel.alertsList : []
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Text { text: modelData.symbol + " (" + modelData.condition + " " + modelData.threshold + ")"; color: MarketTheme.textPrimary; Layout.fillWidth: true }
                                Button {
                                    text: qsTr("Sil")
                                    onClicked: {
                                        win.pendingDeleteKind = "alert"
                                        win.pendingDeleteTarget = modelData.id
                                        win.pendingDeleteLabel = modelData.symbol + " alarmı"
                                        confirmDeleteDialog.open()
                                    }
                                }
                            }
                        }
                    }

                    // Portfolio View
                    DashboardPanel {
                        visible: win.viewMode === "portfolio"
                        title: qsTr("Portföy Takibi (Yalnızca İzleme ve Değerleme)")
                        Layout.fillWidth: true
                        Layout.preferredHeight: 360

                        RowLayout {
                            Layout.fillWidth: true
                            TextField { id: pfName; placeholderText: "Portföy Adı"; Layout.preferredWidth: 160 }
                            Button {
                                text: qsTr("Portföy Oluştur")
                                onClicked: {
                                    if (MarketModel && pfName.text.length > 0) {
                                        MarketModel.createPortfolio(pfName.text, "USD")
                                        pfName.text = ""
                                    }
                                }
                            }
                            TextField { id: pfSym; placeholderText: "Sembol (BTCUSDT)"; Layout.preferredWidth: 120 }
                            TextField { id: pfQty; placeholderText: "Miktar"; Layout.preferredWidth: 80 }
                            Button {
                                text: qsTr("İlk Portföye Ekle")
                                onClicked: {
                                    if (MarketModel && MarketModel.portfoliosList.length > 0 && pfSym.text.length > 0 && Number(pfQty.text) > 0) {
                                        MarketModel.addPortfolioAsset(MarketModel.portfoliosList[0].id, pfSym.text, Number(pfQty.text), 0)
                                        pfSym.text = ""; pfQty.text = ""
                                    }
                                }
                            }
                        }
                        Repeater {
                            model: MarketModel ? MarketModel.portfoliosList : []
                            delegate: ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 4
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: modelData.name + " (" + modelData.baseCurrency + ")"; color: MarketTheme.cyan; font.bold: true; Layout.fillWidth: true }
                                    Text { text: qsTr("Toplam: %1").arg(Number(modelData.totalValue).toFixed(2)); color: MarketTheme.textPrimary }
                                    Button {
                                        text: qsTr("Sil")
                                        onClicked: {
                                            win.pendingDeleteKind = "portfolio"
                                            win.pendingDeleteTarget = modelData.id
                                            win.pendingDeleteLabel = modelData.name || qsTr("Portföy")
                                            confirmDeleteDialog.open()
                                        }
                                    }
                                }
                                Repeater {
                                    model: MarketModel ? MarketModel.portfolioBreakdown(modelData.id) : []
                                    delegate: RowLayout {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        Text { text: modelData.symbol + " × " + modelData.quantity; color: MarketTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 140 }
                                        Rectangle {
                                            Layout.fillWidth: true
                                            height: 8
                                            radius: 4
                                            color: "#050A18"
                                            Rectangle {
                                                width: parent.width * Math.min(1.0, modelData.allocationPercent / 100.0)
                                                height: parent.height
                                                radius: 4
                                                color: MarketTheme.blue
                                            }
                                        }
                                        Text { text: Number(modelData.allocationPercent).toFixed(1) + "%"; color: MarketTheme.cyan; font.pixelSize: 11; Layout.preferredWidth: 48 }
                                    }
                                }
                            }
                        }
                    }

                    // BYOK Settings View
                    DashboardPanel {
                        visible: win.viewMode === "settings"
                        title: qsTr("BYOK API Anahtarı Yönetimi (KDE Wallet)")
                        badgeText: MarketModel && MarketModel.secretStoreAvailable ? "KWALLET HAZIR" : "KWALLET KAPALI"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 320

                        Text {
                            text: qsTr("API anahtarları yalnızca KDE Wallet üzerinde saklanır; SQLite veya düz metin dosyalara asla yazılmaz. Sağlayıcı lisans ve kota koşulları kullanıcı sorumluluğundadır.")
                            color: MarketTheme.textMuted
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            ComboBox { id: byokProvider; model: ["twelvedata", "finnhub"]; Layout.preferredWidth: 150 }
                            TextField { id: byokKeyField; placeholderText: "API Anahtarı"; echoMode: TextInput.Password; Layout.fillWidth: true }
                            Button {
                                text: qsTr("KWallet'a Kaydet")
                                onClicked: {
                                    if (MarketModel) {
                                        byokStatus.text = MarketModel.saveApiKey(byokProvider.currentText, byokKeyField.text) || qsTr("Kaydedildi.")
                                        byokKeyField.text = ""
                                    }
                                }
                            }
                            Button {
                                text: qsTr("Sil")
                                onClicked: {
                                    win.pendingDeleteKind = "byok"
                                    win.pendingDeleteTarget = byokProvider.currentText
                                    win.pendingDeleteLabel = byokProvider.currentText + " API anahtarı"
                                    confirmDeleteDialog.open()
                                }
                            }
                            Button {
                                text: qsTr("Bağlantıyı Test Et")
                                onClicked: if (MarketModel) MarketModel.testProviderConnection(byokProvider.currentText)
                            }
                        }
                        Text { id: byokStatus; text: MarketModel ? MarketModel.connectionTestStatus : ""; color: MarketTheme.cyan; font.pixelSize: 11 }
                    }

                    // Archive & Encrypted Backup Management Panel
                    DashboardPanel {
                        visible: win.viewMode === "settings"
                        title: qsTr("Veri, Arşiv ve Şifreli Yedekleme (AES-256-GCM)")
                        badgeText: "SQLITE WAL + KWALLET"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 210

                        Text {
                            text: MarketModel
                                  ? qsTr("Arşiv Kayıtları — Fiyat Geçmişi: %1  •  Mum: %2  •  Haber: %3  •  Takvim: %4  •  Disk: %5 KB")
                                        .arg(MarketModel.archiveStatsMap.priceHistory || 0)
                                        .arg(MarketModel.archiveStatsMap.candles || 0)
                                        .arg(MarketModel.archiveStatsMap.news || 0)
                                        .arg(MarketModel.archiveStatsMap.calendar || 0)
                                        .arg(Math.round((MarketModel.archiveStatsMap.sizeBytes || 0) / 1024))
                                  : ""
                            color: MarketTheme.textPrimary
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                        Text {
                            text: qsTr("Uyarı: Yedekler KWallet anahtarıyla AES-256-GCM şifrelenir. Şifreleme anahtarı kaybolursa yedek geri yüklenemez. Geri yükleme öncesi mevcut veritabanının kurtarma kopyası otomatik alınır.")
                            color: MarketTheme.warning
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Button {
                                enabled: !(MarketModel && MarketModel.maintenanceBusy)
                                text: MarketModel && MarketModel.maintenanceBusy ? qsTr("İşlem sürüyor…") : qsTr("Saklama Politikasını Uygula (Arşiv Temizle)")
                                onClicked: if (MarketModel) MarketModel.startAsyncArchiveCleanup()
                            }
                        }
                        Text { id: archiveStatusLbl; text: MarketModel ? MarketModel.maintenanceStatus : ""; color: MarketTheme.cyan; font.pixelSize: 11 }
                    }
                }
            }
        }
    }
}
