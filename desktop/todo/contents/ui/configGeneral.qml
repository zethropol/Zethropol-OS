import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: configPage

    property alias cfg_desktopOpacity: desktopOpacitySpin.value
    property alias cfg_popupOpacity: popupOpacitySpin.value
    property alias cfg_useCustomGlassBackground: customBgCheck.checked
    property alias cfg_autoFitScale: autoFitScaleCheck.checked
    property alias cfg_scaleMultiplierPercent: scaleMultiplierSlider.value
    property alias cfg_textScalePercent: textScaleSlider.value
    property alias cfg_notificationsEnabled: notificationsCheck.checked

    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: 12

        CheckBox {
            id: customBgCheck
            text: "Zethropol Neon Lacivert özel cam kart zemini kullan"
        }

        RowLayout {
            spacing: 10
            Label {
                text: "Masaüstü kart opaklığı (%):"
            }
            SpinBox {
                id: desktopOpacitySpin
                from: 45
                to: 100
                stepSize: 5
            }
        }

        RowLayout {
            spacing: 10
            Label {
                text: "Açılır pencere opaklığı (%):"
            }
            SpinBox {
                id: popupOpacitySpin
                from: 55
                to: 100
                stepSize: 5
            }
        }

        CheckBox {
            id: autoFitScaleCheck
            text: "Widget boyutuna göre otomatik orantılı ölçekle"
        }

        RowLayout {
            spacing: 10
            Label {
                text: "Genel ölçek çarpanı:"
            }
            Slider {
                id: scaleMultiplierSlider
                from: 40
                to: 150
                stepSize: 5
                Layout.preferredWidth: 160
            }
            Label {
                text: Math.round(scaleMultiplierSlider.value) + "%"
            }
        }

        RowLayout {
            spacing: 10
            Label {
                text: "Yazı/ölçek çarpanı:"
            }
            Slider {
                id: textScaleSlider
                from: 40
                to: 150
                stepSize: 5
                Layout.preferredWidth: 160
            }
            Label {
                text: Math.round(textScaleSlider.value) + "%"
            }
        }

        CheckBox {
            id: notificationsCheck
            text: "Vadesi gelen görevler için masaüstü bildirimi gönder"
        }
    }
}
