import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: configRoot

    property alias cfg_refreshIntervalSeconds: refreshSpin.value
    property alias cfg_notificationsEnabled: notifyCheck.checked
    property real cfg_notifyMinMagnitude: 5.0
    property alias cfg_surfaceOpacity: opacitySlider.value

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        RowLayout {
            Label { text: "Yenileme aralığı (saniye, en az 10):" }
            SpinBox {
                id: refreshSpin
                from: 10
                to: 600
                stepSize: 5
            }
        }

        CheckBox {
            id: notifyCheck
            text: "Önemli depremlerde sistem bildirimi gönder"
        }

        RowLayout {
            Label {
                text: "Bildirim büyüklük eşiği (M):"
                enabled: notifyCheck.checked
            }
            SpinBox {
                id: magSpin
                enabled: notifyCheck.checked
                from: 30
                to: 80
                stepSize: 5
                value: Math.round(configRoot.cfg_notifyMinMagnitude * 10)
                textFromValue: function(val) {
                    return (val / 10.0).toFixed(1)
                }
                valueFromText: function(text) {
                    const parsed = parseFloat(text.replace(",", "."))
                    return isNaN(parsed) ? 50 : Math.round(parsed * 10)
                }
                onValueModified: configRoot.cfg_notifyMinMagnitude = value / 10.0
            }
        }

        RowLayout {
            Label { text: "Kart opaklığı:" }
            Slider {
                id: opacitySlider
                from: 0.45
                to: 1.0
                stepSize: 0.05
            }
            Label {
                text: Math.round(opacitySlider.value * 100) + "%"
            }
        }

        Item { Layout.fillHeight: true }
    }
}
