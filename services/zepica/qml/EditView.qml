import QtQuick
import QtQuick.Layouts

Item {
    id: editView
    objectName: "zepicaEditView"

    ColumnLayout {
        anchors.fill: parent
        spacing: ZepicaTheme.spacingMd

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight + ZepicaTheme.spacingMd * 2
            radius: ZepicaTheme.radiusLg
            color: ZepicaTheme.bgSurface
            border.width: 1
            border.color: ZepicaTheme.borderSubtle

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.margins: ZepicaTheme.spacingMd
                spacing: ZepicaTheme.spacingXs

                Text {
                    text: "Edit — Gelişmiş Görsel Düzenleme"
                    textFormat: Text.PlainText
                    color: ZepicaTheme.textPrimary
                    font.pixelSize: 17
                    font.bold: true
                }

                Text {
                    Layout.fillWidth: true
                    text: "Mevcut arka uç yalnızca metinden görsele (txt2img) üretimini destekler. Aşağıdaki düzenleme iş akışları henüz desteklenmemektedir."
                    textFormat: Text.PlainText
                    color: ZepicaTheme.textSecondary
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: editView.width < 880 ? 1 : 2
            columnSpacing: ZepicaTheme.spacingMd
            rowSpacing: ZepicaTheme.spacingMd

            Repeater {
                model: [
                    { title: "Img2img", desc: "Mevcut bir görseli rehber alarak yeni varyasyon üretme." },
                    { title: "Inpainting", desc: "Maskelenmiş görsel bölgelerini yeniden oluşturma." },
                    { title: "ControlNet", desc: "Poz, derinlik veya kenar haritası ile yapısal yönlendirme." },
                    { title: "Referans Görsel", desc: "Stil veya karakter tutarlılığı için görsel referans bağlama." }
                ]

                delegate: ZepicaSurfaceCard {
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    title: modelData.title

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: ZepicaTheme.spacingSm

                        Text {
                            Layout.fillWidth: true
                            text: modelData.desc
                            textFormat: Text.PlainText
                            color: ZepicaTheme.textSecondary
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }

                        Rectangle {
                            implicitWidth: badgeLbl.implicitWidth + 16
                            implicitHeight: 24
                            radius: ZepicaTheme.radiusSm
                            color: ZepicaTheme.bgSurfaceSecondary
                            border.width: 1
                            border.color: ZepicaTheme.borderStrong

                            Text {
                                id: badgeLbl
                                anchors.centerIn: parent
                                text: "Henüz desteklenmiyor"
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textMuted
                                font.pixelSize: 11
                            }
                        }

                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }
    }
}
