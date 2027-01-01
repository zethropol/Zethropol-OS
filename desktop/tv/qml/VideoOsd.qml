pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts

Rectangle {
    id: osdRoot
    implicitHeight: 54
    radius: 14
    layer.enabled: true
    layer.effect: MultiEffect {
        shadowEnabled: true
        shadowBlur: 0.7
        shadowVerticalOffset: 4
        shadowColor: TvTheme.shadowColor
    }
    gradient: Gradient {
        GradientStop { position: 0.0; color: Qt.rgba(TvTheme.bgBase.r, TvTheme.bgBase.g, TvTheme.bgBase.b, 0.93) }
        GradientStop { position: 1.0; color: Qt.rgba(TvTheme.bgDeep.r, TvTheme.bgDeep.g, TvTheme.bgDeep.b, 0.93) }
    }
    border.color: TvTheme.accentSecondary
    border.width: 1

    property var player: null
    property bool sidebarOpen: true
    property bool epgPinned: true
    property bool isFullScreen: false
    property bool osdVisible: true
    readonly property bool hovered: osdHover.hovered
    readonly property bool compactMode: width < 1040
    readonly property bool ultraCompactMode: width < 760
    clip: true

    signal requestToggleSidebar()
    signal requestToggleEpg()
    signal requestToggleMiniMode()
    signal requestToggleFullScreen()
    signal requestOpenImport()
    signal requestPreviousChannel()
    signal requestNextChannel()
    signal userActivity()

    visible: opacity > 0.01
    opacity: osdVisible ? 1.0 : 0.0

    Behavior on opacity {
        NumberAnimation { duration: 180 }
    }

    HoverHandler {
        id: osdHover
        onHoveredChanged: {
            if (hovered) osdRoot.userActivity()
        }
    }

    component OsdBtn: Rectangle {
        id: btn
        property string labelText: ""
        property bool activeHighlight: false
        property string tipText: ""
        signal clicked()

        radius: 9
        implicitHeight: 34
        implicitWidth: Math.max(osdRoot.compactMode ? 30 : 36, btnLabel.implicitWidth + (osdRoot.compactMode ? 12 : 18))
        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: btn.activeHighlight
                    ? (btnMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textPrimary)
                    : (btnMouse.containsMouse ? TvTheme.bgSurface : TvTheme.bgBase)
            }
            GradientStop {
                position: 1.0
                color: btn.activeHighlight
                    ? (btnMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textSecondary)
                    : (btnMouse.containsMouse ? TvTheme.bgBase : TvTheme.bgDeep)
            }
        }
        border.color: btn.activeHighlight
            ? TvTheme.accentPrimary
            : (btnMouse.containsMouse ? TvTheme.accentPrimary : TvTheme.bgSurfaceAlt)
        border.width: 1

        Label {
            id: btnLabel
            anchors.centerIn: parent
            text: btn.labelText
            color: btn.activeHighlight ? TvTheme.bgDeep : TvTheme.textPrimary
            font.pixelSize: 12
            font.bold: btn.activeHighlight
        }

        ToolTip.visible: btnMouse.containsMouse && btn.tipText.length > 0
        ToolTip.text: btn.tipText
        ToolTip.delay: 500

        MouseArea {
            id: btnMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                osdRoot.userActivity()
                btn.clicked()
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: osdRoot.compactMode ? 8 : 12
        anchors.rightMargin: osdRoot.compactMode ? 8 : 12
        spacing: osdRoot.ultraCompactMode ? 4 : (osdRoot.compactMode ? 5 : 8)

        OsdBtn {
            objectName: "osdPlayPauseButton"
            labelText: {
                var playing = (osdRoot.player && osdRoot.player.playbackState === "playing")
                if (osdRoot.ultraCompactMode) return playing ? "⏸" : "▶"
                return playing ? "⏸ Duraklat" : "▶ Oynat"
            }
            activeHighlight: true
            tipText: "Oynat / Duraklat (Boşluk)"
            onClicked: if (osdRoot.player) osdRoot.player.togglePause()
        }

        OsdBtn {
            objectName: "osdStopButton"
            labelText: "■"
            tipText: "Yayını Durdur"
            onClicked: if (osdRoot.player) osdRoot.player.stop()
        }

        OsdBtn {
            objectName: "osdPrevChannelButton"
            labelText: osdRoot.compactMode ? "⟨" : "⟨ Önceki"
            tipText: "Önceki Kanal (Yukarı / PgUp)"
            onClicked: osdRoot.requestPreviousChannel()
        }

        OsdBtn {
            objectName: "osdNextChannelButton"
            labelText: osdRoot.compactMode ? "⟩" : "Sonraki ⟩"
            tipText: "Sonraki Kanal (Aşağı / PgDn)"
            onClicked: osdRoot.requestNextChannel()
        }

        Rectangle {
            Layout.preferredWidth: 1
            Layout.preferredHeight: 24
            color: TvTheme.bgSurface
        }

        OsdBtn {
            objectName: "osdMuteButton"
            labelText: (osdRoot.player && osdRoot.player.muted) ? "🔇" : "🔊"
            tipText: (osdRoot.player && osdRoot.player.audioStatus.length > 0)
                ? ("Sessiz (M) • " + osdRoot.player.audioStatus)
                : "Sessiz (M)"
            onClicked: if (osdRoot.player) osdRoot.player.muted = !osdRoot.player.muted
        }

        Slider {
            id: volumeSlider
            objectName: "osdVolumeSlider"
            Layout.preferredWidth: osdRoot.ultraCompactMode ? 56 : (osdRoot.compactMode ? 72 : 100)
            from: 0
            to: 100
            stepSize: 1
            value: osdRoot.player ? osdRoot.player.volume : 80
            onMoved: {
                if (osdRoot.player) {
                    osdRoot.player.muted = false
                    osdRoot.player.volume = Math.round(value)
                }
                osdRoot.userActivity()
            }
        }

        Label {
            text: (osdRoot.player && osdRoot.player.muted)
                ? "0%"
                : ((osdRoot.player ? osdRoot.player.volume : 80) + "%")
            color: TvTheme.textSecondary
            font.pixelSize: 11
            Layout.preferredWidth: 32
        }

        Rectangle {
            objectName: "osdAudioStatusBadge"
            visible: osdRoot.player !== null
                     && osdRoot.player.playbackState === "playing"
                     && (!osdRoot.player.hasAudioTrack || osdRoot.player.audioOutputError)
            radius: 7
            implicitHeight: 24
            implicitWidth: audioBadgeLbl.implicitWidth + 14
            color: (osdRoot.player && osdRoot.player.audioOutputError) ? TvTheme.bgBase : TvTheme.bgSurface
            border.color: (osdRoot.player && osdRoot.player.audioOutputError) ? TvTheme.liveRed : TvTheme.warningAmber
            border.width: 1

            Label {
                id: audioBadgeLbl
                anchors.centerIn: parent
                text: (osdRoot.player && osdRoot.player.audioOutputError) ? "Ses Hatası" : "Ses İzi Yok"
                color: (osdRoot.player && osdRoot.player.audioOutputError) ? TvTheme.textSecondary : TvTheme.warningAmber
                font.pixelSize: 10
                font.bold: true
            }

            ToolTip.visible: audioBadgeHover.hovered && osdRoot.player !== null && osdRoot.player.audioStatus.length > 0
            ToolTip.text: osdRoot.player ? osdRoot.player.audioStatus : ""
            ToolTip.delay: 250

            HoverHandler {
                id: audioBadgeHover
            }
        }

        Item { Layout.fillWidth: true }

        OsdBtn {
            objectName: "osdAspectButton"
            labelText: {
                var a = osdRoot.player ? osdRoot.player.aspectRatio : "auto"
                if (osdRoot.compactMode) {
                    if (a === "auto") return "Oto"
                    if (a === "fill") return "Doldur"
                    return a
                }
                if (a === "auto") return "Oran: Oto"
                if (a === "fill") return "Oran: Doldur"
                return "Oran: " + a
            }
            tipText: "Görüntü en-boy oranını değiştir"
            onClicked: if (osdRoot.player) osdRoot.player.cycleAspectRatio()
        }

        OsdBtn {
            objectName: "osdImportButton"
            labelText: osdRoot.compactMode ? "+ M3U" : "+ M3U / EPG"
            tipText: "M3U kanal listesi veya XMLTV EPG ekle"
            onClicked: osdRoot.requestOpenImport()
        }

        OsdBtn {
            objectName: "osdEpgButton"
            labelText: "EPG"
            activeHighlight: osdRoot.epgPinned
            tipText: "Alt 2 saatlik yayın akışı şeridini sabitle / gizle (E)"
            onClicked: osdRoot.requestToggleEpg()
        }

        OsdBtn {
            objectName: "osdMiniModeButton"
            labelText: osdRoot.compactMode ? "▣" : "▣ Mini Mod"
            activeHighlight: ChannelBridge.currentChannelIsRadio
            tipText: "Kompakt Mini Mod oynatıcıya geç (I)"
            onClicked: osdRoot.requestToggleMiniMode()
        }

        OsdBtn {
            objectName: "osdSidebarButton"
            labelText: osdRoot.compactMode
                ? (osdRoot.sidebarOpen ? "⟩" : "⟨")
                : (osdRoot.sidebarOpen ? "Kanallar ⟩" : "⟨ Kanallar")
            activeHighlight: osdRoot.sidebarOpen
            tipText: "Sağ kanal listesini aç / daralt (C)"
            onClicked: osdRoot.requestToggleSidebar()
        }

        OsdBtn {
            objectName: "osdFullscreenButton"
            labelText: osdRoot.compactMode
                ? (osdRoot.isFullScreen ? "⤡" : "⤢")
                : (osdRoot.isFullScreen ? "⤡ Çık" : "⤢ Tam Ekran")
            tipText: "Tam Ekran (F / F11)"
            onClicked: osdRoot.requestToggleFullScreen()
        }
    }
}
