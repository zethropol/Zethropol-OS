import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: fullRoot

    required property var quakeModel
    property real surfaceOpacity: 0.92
    readonly property real clampedOpacity: Math.max(0.45, Math.min(1.0, surfaceOpacity))

    readonly property color themeBgBase: Kirigami.Theme.backgroundColor
    readonly property color themeBgSurface: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeTextMain: Kirigami.Theme.textColor
    readonly property color themeTextMuted: Kirigami.Theme.disabledTextColor
    readonly property color themeHighlightText: Kirigami.Theme.highlightedTextColor

    signal detailRequested(int rowIndex)
    signal allDetailsRequested()
    signal refreshRequested()

    implicitWidth: 380
    implicitHeight: 520
    Layout.minimumWidth: 320
    Layout.minimumHeight: 420
    Layout.preferredWidth: 380
    Layout.preferredHeight: 520

    function magnitudeColor(mag) {
        if (mag >= 5.0) return "#EF4444"
        if (mag >= 4.0) return "#F59E0B"
        if (mag >= 3.0) return fullRoot.themeAccent
        return Qt.rgba(fullRoot.themeTextMain.r, fullRoot.themeTextMain.g, fullRoot.themeTextMain.b, 0.78)
    }

    Rectangle {
        id: cardBg
        objectName: "earthquakeCardBg"
        anchors.fill: parent
        radius: 16
        clip: true
        color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, fullRoot.clampedOpacity)
        border.width: 1
        border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.45)
        layer.enabled: true
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowBlur: 0.68
            shadowVerticalOffset: 4
            shadowColor: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.28)
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 10

            // Header
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 46
                radius: 11
                gradient: Gradient {
                    GradientStop { position: 0.0; color: fullRoot.themeBgSurface }
                    GradientStop { position: 1.0; color: fullRoot.themeBgBase }
                }
                border.width: 1
                border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.40)

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 8

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            objectName: "earthquakeTitleLabel"
                            text: "Türkiye Deprem Takip"
                            textFormat: Text.PlainText
                            color: fullRoot.themeTextMain
                            font.pixelSize: 14
                            font.bold: true
                        }
                        Text {
                            objectName: "earthquakeSourceStatusLabel"
                            text: "AFAD • "
                                  + (fullRoot.quakeModel && fullRoot.quakeModel.lastUpdatedTurkeyText.length > 0
                                     ? fullRoot.quakeModel.lastUpdatedTurkeyText
                                     : "Bekleniyor...")
                            textFormat: Text.PlainText
                            color: fullRoot.themeTextMuted
                            font.pixelSize: 10
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ZethropolButton {
                        objectName: "earthquakeAllDetailsButton"
                        text: "Tümü"
                        tone: "secondary"
                        enabled: Boolean(fullRoot.quakeModel && fullRoot.quakeModel.allEvents && fullRoot.quakeModel.allEvents.length > 0)
                        onClicked: fullRoot.allDetailsRequested()
                    }

                    ZethropolButton {
                        objectName: "earthquakeRefreshButton"
                        text: (fullRoot.quakeModel && fullRoot.quakeModel.loading) ? "..." : "Yenile"
                        tone: "primary"
                        enabled: !(fullRoot.quakeModel && fullRoot.quakeModel.loading)
                        onClicked: fullRoot.refreshRequested()
                    }
                }
            }

            // Stale / network error banner
            Rectangle {
                objectName: "earthquakeStaleBanner"
                Layout.fillWidth: true
                visible: Boolean(fullRoot.quakeModel)
                         && (fullRoot.quakeModel.staleData || fullRoot.quakeModel.lastError.length > 0)
                implicitHeight: staleLbl.implicitHeight + 12
                radius: 8
                color: Qt.rgba(0.96, 0.62, 0.04, 0.16)
                border.width: 1
                border.color: "#F59E0B"

                Text {
                    id: staleLbl
                    anchors.fill: parent
                    anchors.margins: 6
                    text: (fullRoot.quakeModel && fullRoot.quakeModel.lastError.length > 0)
                        ? ("Güncel değil — " + fullRoot.quakeModel.lastError)
                        : "Önbellekteki son geçerli veriler gösteriliyor."
                    textFormat: Text.PlainText
                    color: "#F59E0B"
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                }
            }

            // 24h Statistics bar
            Rectangle {
                objectName: "earthquakeStatsBar"
                Layout.fillWidth: true
                implicitHeight: statsCol.implicitHeight + 14
                radius: 10
                gradient: Gradient {
                    GradientStop { position: 0.0; color: fullRoot.themeBgSurface }
                    GradientStop { position: 1.0; color: fullRoot.themeBgBase }
                }
                border.width: 1
                border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)

                ColumnLayout {
                    id: statsCol
                    anchors.fill: parent
                    anchors.margins: 7
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                text: "24s Toplam"
                                textFormat: Text.PlainText
                                color: fullRoot.themeTextMuted
                                font.pixelSize: 9
                            }
                            Text {
                                objectName: "statsTotal24hLabel"
                                text: String(fullRoot.quakeModel ? fullRoot.quakeModel.total24h : 0)
                                      + (fullRoot.quakeModel && fullRoot.quakeModel.truncated24h ? "+" : "")
                                textFormat: Text.PlainText
                                color: fullRoot.themeTextMain
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                text: "En Büyük (24s)"
                                textFormat: Text.PlainText
                                color: fullRoot.themeTextMuted
                                font.pixelSize: 9
                            }
                            Text {
                                objectName: "statsMaxMag24hLabel"
                                text: (fullRoot.quakeModel && fullRoot.quakeModel.maxMagnitude24h > 0)
                                    ? fullRoot.quakeModel.maxMagnitude24h.toFixed(1)
                                    : "—"
                                textFormat: Text.PlainText
                                color: fullRoot.magnitudeColor(fullRoot.quakeModel ? fullRoot.quakeModel.maxMagnitude24h : 0)
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                text: "M ≥ 4.0 (24s)"
                                textFormat: Text.PlainText
                                color: fullRoot.themeTextMuted
                                font.pixelSize: 9
                            }
                            Text {
                                objectName: "statsM4PlusLabel"
                                text: String(fullRoot.quakeModel ? fullRoot.quakeModel.m4PlusCount24h : 0)
                                      + (fullRoot.quakeModel && fullRoot.quakeModel.truncated24h ? "+" : "")
                                textFormat: Text.PlainText
                                color: "#F59E0B"
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }
                    }

                    Text {
                        objectName: "statsTruncatedNotice"
                        Layout.fillWidth: true
                        visible: Boolean(fullRoot.quakeModel) && fullRoot.quakeModel.truncated24h
                        text: "Not: AFAD 1000 kayıt sınırına ulaşıldı; 24 saat istatistikleri eksiktir."
                        textFormat: Text.PlainText
                        color: "#F59E0B"
                        font.pixelSize: 9
                        wrapMode: Text.WordWrap
                    }
                }
            }

            // Quick magnitude filter bar
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: [
                        { label: "M ≥ 4.0", minMag: 4.0, objName: "filterM4Button" },
                        { label: "M ≥ 3.0", minMag: 3.0, objName: "filterM3Button" },
                        { label: "Tümü", minMag: 0.0, objName: "filterAllButton" }
                    ]

                    delegate: ZethropolButton {
                        required property var modelData
                        objectName: modelData.objName
                        Layout.fillWidth: true
                        implicitHeight: 26
                        text: modelData.label
                        tone: (fullRoot.quakeModel
                               && Math.abs(fullRoot.quakeModel.displayMinMagnitude - modelData.minMag) < 0.01)
                              ? "primary" : "secondary"
                        onClicked: {
                            if (fullRoot.quakeModel) {
                                fullRoot.quakeModel.displayMinMagnitude = modelData.minMag
                            }
                        }
                    }
                }
            }

            // Top 10 newest earthquakes list
            ListView {
                id: quakeListView
                objectName: "earthquakeListView"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 5
                model: fullRoot.quakeModel

                ColumnLayout {
                    objectName: "earthquakeEmptyState"
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 24, 280)
                    spacing: 8
                    visible: quakeListView.count === 0

                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: (fullRoot.quakeModel && fullRoot.quakeModel.loading)
                            ? "AFAD verileri yükleniyor..."
                            : (fullRoot.quakeModel && fullRoot.quakeModel.displayMinMagnitude > 0
                               ? ("Son 24 saatte M ≥ " + fullRoot.quakeModel.displayMinMagnitude.toFixed(1) + " deprem kaydedilmedi.")
                               : "Son 24 saatte deprem kaydedilmedi.")
                        textFormat: Text.PlainText
                        color: fullRoot.themeTextMuted
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                    }

                    ZethropolButton {
                        Layout.alignment: Qt.AlignHCenter
                        visible: !(fullRoot.quakeModel && fullRoot.quakeModel.loading)
                                 && Boolean(fullRoot.quakeModel && fullRoot.quakeModel.allEvents && fullRoot.quakeModel.allEvents.length > 0)
                        text: "Tüm Depremleri Göster (" + (fullRoot.quakeModel && fullRoot.quakeModel.allEvents ? fullRoot.quakeModel.allEvents.length : 0) + ")"
                        tone: "primary"
                        onClicked: fullRoot.allDetailsRequested()
                    }
                }

                delegate: Rectangle {
                    id: rowCard
                    required property int index
                    required property double magnitude
                    required property string magnitudeType
                    required property double depthKm
                    required property string location
                    required property string province
                    required property string timestampTurkeyText
                    required property string relativeTimeText

                    objectName: "quakeRow_" + index
                    width: quakeListView.width
                    height: 46
                    radius: 9
                    gradient: Gradient {
                        GradientStop {
                            position: 0.0
                            color: rowMouse.containsMouse
                                ? Qt.lighter(fullRoot.themeBgSurface, 1.15)
                                : fullRoot.themeBgSurface
                        }
                        GradientStop {
                            position: 1.0
                            color: rowMouse.containsMouse
                                ? Qt.lighter(fullRoot.themeBgBase, 1.12)
                                : fullRoot.themeBgBase
                        }
                    }
                    border.width: 1
                    border.color: rowMouse.containsMouse
                        ? fullRoot.themeAccent
                        : Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.30)

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        spacing: 8

                        Rectangle {
                            Layout.preferredWidth: 42
                            Layout.preferredHeight: 28
                            radius: 7
                            color: fullRoot.themeBgBase
                            border.width: 1
                            border.color: fullRoot.magnitudeColor(rowCard.magnitude)

                            Text {
                                anchors.centerIn: parent
                                text: rowCard.magnitude.toFixed(1)
                                textFormat: Text.PlainText
                                color: fullRoot.magnitudeColor(rowCard.magnitude)
                                font.pixelSize: 12
                                font.bold: true
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text {
                                Layout.fillWidth: true
                                text: rowCard.location.length > 0 ? rowCard.location : rowCard.province
                                textFormat: Text.PlainText
                                color: fullRoot.themeTextMain
                                font.pixelSize: 11
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: (rowCard.relativeTimeText.length > 0 ? (rowCard.relativeTimeText + " • ") : "")
                                      + rowCard.depthKm.toFixed(1) + " km"
                                      + (rowCard.magnitudeType.length > 0 ? (" • " + rowCard.magnitudeType) : "")
                                      + " • " + rowCard.timestampTurkeyText
                                textFormat: Text.PlainText
                                color: fullRoot.themeTextMuted
                                font.pixelSize: 9
                                elide: Text.ElideRight
                            }
                        }

                        Text {
                            text: "⟩"
                            textFormat: Text.PlainText
                            color: rowMouse.containsMouse ? fullRoot.themeAccent : fullRoot.themeTextMuted
                            font.pixelSize: 13
                            font.bold: true
                        }
                    }

                    MouseArea {
                        id: rowMouse
                        objectName: "quakeRowMouse_" + rowCard.index
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: fullRoot.detailRequested(rowCard.index)
                    }
                }
            }
        }
    }
}
