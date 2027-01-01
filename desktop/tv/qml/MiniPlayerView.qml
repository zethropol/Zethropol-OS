pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: miniRoot
    objectName: "miniPlayerView"
    color: TvTheme.bgDeep
    clip: true

    property var player: null

    signal requestExitMiniMode()
    signal requestPreviousChannel()
    signal requestNextChannel()

    readonly property bool isPlaying: player !== null && player.playbackState === "playing"
    readonly property bool isRadio: ChannelBridge.currentChannelIsRadio

    // Controlled Electric Cyan -> Electric Blue neon top rim
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: TvTheme.accentPrimary }
            GradientStop { position: 0.5; color: TvTheme.accentSecondary }
            GradientStop { position: 1.0; color: TvTheme.accentPrimary }
        }
    }

    // Elevated Neon Navy card with Orbit Chrome metallic inner rim
    Rectangle {
        anchors.fill: parent
        anchors.margins: 10
        radius: 14
        gradient: Gradient {
            GradientStop { position: 0.0; color: TvTheme.bgBase }
            GradientStop { position: 1.0; color: TvTheme.bgDeep }
        }
        border.color: TvTheme.accentSecondary
        border.width: 1

        // Subtle chrome top bevel highlight
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            height: 1
            color: Qt.rgba(TvTheme.textPrimary.r, TvTheme.textPrimary.g, TvTheme.textPrimary.b, 0.27)
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 12

            // Top row: visualizer badge + station info + return to full TV mode
            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                // Neon equalizer / icon box
                Rectangle {
                    Layout.preferredWidth: 46
                    Layout.preferredHeight: 46
                    radius: 12
                    color: TvTheme.bgDeep
                    border.color: miniRoot.isRadio ? TvTheme.accentPrimary : TvTheme.accentSecondary
                    border.width: 1.5

                    Row {
                        anchors.centerIn: parent
                        spacing: 3

                        Repeater {
                            model: 4
                            Rectangle {
                                id: eqBar
                                required property int index
                                width: 4
                                height: 20
                                radius: 2
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: -10
                                color: index % 2 === 0 ? TvTheme.accentPrimary : TvTheme.accentSecondary
                                transform: Scale {
                                    id: eqScale
                                    origin.x: 2
                                    origin.y: 20
                                    yScale: miniRoot.isPlaying ? 0.65 : 0.3

                                    SequentialAnimation on yScale {
                                        running: miniRoot.isPlaying && miniRoot.visible
                                        loops: Animation.Infinite
                                        NumberAnimation {
                                            from: 0.35 + (eqBar.index % 2) * 0.1
                                            to: 0.95 - (eqBar.index % 2) * 0.15
                                            duration: 620 + eqBar.index * 110
                                            easing.type: Easing.InOutSine
                                        }
                                        NumberAnimation {
                                            from: 0.95 - (eqBar.index % 2) * 0.15
                                            to: 0.35 + (eqBar.index % 2) * 0.1
                                            duration: 620 + eqBar.index * 110
                                            easing.type: Easing.InOutSine
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Station name & category/radio badge
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Label {
                        objectName: "miniModeChannelTitle"
                        Layout.fillWidth: true
                        text: ChannelBridge.currentChannelName.length > 0
                            ? ChannelBridge.currentChannelName
                            : "Zethropol TV • Mini Mod"
                        color: TvTheme.textPrimary
                        font.pixelSize: 16
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    RowLayout {
                        spacing: 6

                        Rectangle {
                            objectName: "miniModeCategoryBadge"
                            radius: 8
                            color: TvTheme.bgBase
                            border.color: miniRoot.isRadio ? TvTheme.accentPrimary : TvTheme.accentSecondary
                            border.width: 1
                            implicitWidth: badgeLbl.implicitWidth + 12
                            implicitHeight: 20

                            Label {
                                id: badgeLbl
                                anchors.centerIn: parent
                                text: miniRoot.isRadio
                                    ? ("♫ RADYO • " + (ChannelBridge.currentChannelGroup.length > 0 ? ChannelBridge.currentChannelGroup : "Radyo"))
                                    : ("TV • " + (ChannelBridge.currentChannelGroup.length > 0 ? ChannelBridge.currentChannelGroup : "Genel"))
                                color: miniRoot.isRadio ? TvTheme.accentPrimary : TvTheme.textPrimary
                                font.pixelSize: 10
                                font.bold: true
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            text: {
                                if (StreamResolverBridge.resolving || (miniRoot.player && miniRoot.player.playbackState === "resolving"))
                                    return StreamResolverBridge.statusMessage.length > 0 ? StreamResolverBridge.statusMessage : "Yedek kaynak deneniyor..."
                                if (!miniRoot.player) return "Hazır"
                                if (miniRoot.player.playbackState === "playing") return "● Canlı Yayın"
                                if (miniRoot.player.playbackState === "paused") return "Duraklatıldı"
                                if (miniRoot.player.playbackState === "buffering") return "Arabelleğe alınıyor..."
                                if (miniRoot.player.playbackState === "loading") return "Bağlanıyor..."
                                if (miniRoot.player.playbackState === "error")
                                    return miniRoot.player.errorMessage.length > 0 ? miniRoot.player.errorMessage : "Bağlantı Hatası"
                                return "Hazır"
                            }
                            color: (miniRoot.player && miniRoot.player.playbackState === "error")
                                ? TvTheme.textMuted
                                : (miniRoot.isPlaying ? TvTheme.accentPrimary : TvTheme.textSecondary)
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }
                }

                // Return to full TV mode button (Orbit Chrome metallic surface)
                Rectangle {
                    objectName: "miniModeExpandButton"
                    radius: 9
                    implicitWidth: expandLbl.implicitWidth + 18
                    implicitHeight: 32
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: expandMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textPrimary }
                        GradientStop { position: 1.0; color: expandMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textPrimary }
                    }
                    border.color: expandMouse.containsMouse ? TvTheme.accentPrimary : TvTheme.textSecondary
                    border.width: 1

                    Label {
                        id: expandLbl
                        anchors.centerIn: parent
                        text: "⤢ Tam TV"
                        color: TvTheme.bgDeep
                        font.pixelSize: 11
                        font.bold: true
                    }

                    MouseArea {
                        id: expandMouse
                        objectName: "miniModeExpandMouseArea"
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: miniRoot.requestExitMiniMode()
                    }
                }
            }

            // Divider
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: TvTheme.bgSurfaceAlt
            }

            // Controls row: Prev, Play/Pause, Next, Mute, Volume Slider
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                // Previous Radio / Channel (Orbit Chrome surface)
                Rectangle {
                    objectName: "miniModePrevButton"
                    radius: 9
                    implicitWidth: 36
                    implicitHeight: 34
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: prevMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textPrimary }
                        GradientStop { position: 1.0; color: prevMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textSecondary }
                    }
                    border.color: prevMouse.containsMouse ? TvTheme.accentPrimary : TvTheme.textMuted
                    border.width: 1

                    Label {
                        anchors.centerIn: parent
                        text: "⏮"
                        color: TvTheme.bgDeep
                        font.pixelSize: 13
                    }

                    MouseArea {
                        id: prevMouse
                        objectName: "miniModePrevMouseArea"
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: miniRoot.requestPreviousChannel()
                    }
                }

                // Play / Pause (Orbit Chrome primary with Electric Cyan rim)
                Rectangle {
                    objectName: "miniModePlayPauseButton"
                    radius: 9
                    implicitWidth: playLbl.implicitWidth + 20
                    implicitHeight: 34
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: playMouse.containsMouse ? TvTheme.accentPrimary : TvTheme.textPrimary }
                        GradientStop { position: 1.0; color: playMouse.containsMouse ? TvTheme.accentSecondary : TvTheme.textPrimary }
                    }
                    border.color: TvTheme.accentPrimary
                    border.width: 1.5

                    Label {
                        id: playLbl
                        anchors.centerIn: parent
                        text: miniRoot.isPlaying ? "⏸ Duraklat" : "▶ Oynat"
                        color: TvTheme.bgDeep
                        font.pixelSize: 12
                        font.bold: true
                    }

                    MouseArea {
                        id: playMouse
                        objectName: "miniModePlayPauseMouseArea"
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: if (miniRoot.player) miniRoot.player.togglePause()
                    }
                }

                // Next Radio / Channel (Orbit Chrome surface)
                Rectangle {
                    objectName: "miniModeNextButton"
                    radius: 9
                    implicitWidth: 36
                    implicitHeight: 34
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: nextMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textPrimary }
                        GradientStop { position: 1.0; color: nextMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textSecondary }
                    }
                    border.color: nextMouse.containsMouse ? TvTheme.accentPrimary : TvTheme.textMuted
                    border.width: 1

                    Label {
                        anchors.centerIn: parent
                        text: "⏭"
                        color: TvTheme.bgDeep
                        font.pixelSize: 13
                    }

                    MouseArea {
                        id: nextMouse
                        objectName: "miniModeNextMouseArea"
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: miniRoot.requestNextChannel()
                    }
                }

                Item { Layout.preferredWidth: 4 }

                // Mute toggle (Orbit Chrome surface)
                Rectangle {
                    objectName: "miniModeMuteButton"
                    radius: 9
                    implicitWidth: 34
                    implicitHeight: 34
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: muteMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textPrimary }
                        GradientStop { position: 1.0; color: muteMouse.containsMouse ? TvTheme.textPrimary : TvTheme.textSecondary }
                    }
                    border.color: (miniRoot.player && miniRoot.player.muted)
                        ? TvTheme.warningAmber
                        : (muteMouse.containsMouse ? TvTheme.accentPrimary : TvTheme.textMuted)
                    border.width: 1

                    Label {
                        anchors.centerIn: parent
                        text: (miniRoot.player && miniRoot.player.muted) ? "🔇" : "🔊"
                        color: TvTheme.bgDeep
                        font.pixelSize: 13
                    }

                    MouseArea {
                        id: muteMouse
                        objectName: "miniModeMuteMouseArea"
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: if (miniRoot.player) miniRoot.player.muted = !miniRoot.player.muted
                    }
                }

                // Volume slider
                Slider {
                    id: miniVolSlider
                    objectName: "miniModeVolumeSlider"
                    Layout.fillWidth: true
                    from: 0
                    to: 100
                    stepSize: 1
                    value: miniRoot.player ? miniRoot.player.volume : 80
                    onMoved: {
                        if (miniRoot.player) {
                            miniRoot.player.muted = false
                            miniRoot.player.volume = Math.round(value)
                        }
                    }

                    background: Rectangle {
                        x: miniVolSlider.leftPadding
                        y: miniVolSlider.topPadding + miniVolSlider.availableHeight / 2 - height / 2
                        width: miniVolSlider.availableWidth
                        height: 5
                        radius: 2.5
                        color: TvTheme.bgSurface

                        Rectangle {
                            width: miniVolSlider.visualPosition * parent.width
                            height: parent.height
                            radius: 2.5
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: TvTheme.accentSecondary }
                                GradientStop { position: 1.0; color: TvTheme.accentPrimary }
                            }
                        }
                    }

                    handle: Rectangle {
                        x: miniVolSlider.leftPadding + miniVolSlider.visualPosition * (miniVolSlider.availableWidth - width)
                        y: miniVolSlider.topPadding + miniVolSlider.availableHeight / 2 - height / 2
                        implicitWidth: 14
                        implicitHeight: 14
                        radius: 7
                        color: TvTheme.accentPrimary
                        border.color: TvTheme.textPrimary
                        border.width: 1.5
                    }
                }

                Label {
                    text: (miniRoot.player && miniRoot.player.muted)
                        ? "0%"
                        : ((miniRoot.player ? miniRoot.player.volume : 80) + "%")
                    color: TvTheme.textSecondary
                    font.pixelSize: 11
                    font.bold: true
                    Layout.preferredWidth: 32
                    horizontalAlignment: Text.AlignRight
                }
            }
        }
    }
}
