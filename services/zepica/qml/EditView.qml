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
                    text: "Mevcut sd-cli + illustrious-xl-v2.0 altyapısı metinden görsele (txt2img), görselden görsele (img2img) ve maskeli düzenleme (inpainting) akışlarını destekler. Ek model gerektiren özellikler aşağıda açıkça belirtilmiştir."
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
                    { title: "Img2img (Görselden Görsel)", desc: "Mevcut bir görseli referans alarak (--init-img, --strength) yeni varyasyon üretme.", badge: "Studio'da aktif" },
                    { title: "Inpainting (Maskeli Düzenleme)", desc: "Yüklenen maske görselindeki (--mask) beyaz bölgeleri yeniden oluşturma.", badge: "Studio'da aktif" },
                    { title: "Outpainting (Görsel Genişletme)", desc: "Görsel sınırlarının dışına tuval genişletme ve kenar maskesi hattı gerektirir.", badge: "Henüz desteklenmiyor" },
                    { title: "Kişi / Sanal Kıyafet & Kimlik Koruma", desc: "Yüz/kimlik koruma ve kıyafet deneme için IP-Adapter / InstantID / ControlNet yardımcı modeli gerektirir.", badge: "Henüz desteklenmiyor" }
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
                                text: modelData.badge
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
