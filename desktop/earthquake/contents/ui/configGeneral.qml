import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: configRoot

    property alias cfg_refreshIntervalSeconds: refreshSpin.value
    property alias cfg_notificationsEnabled: notifyCheck.checked
    property alias cfg_notifyMinMagnitude: magSpin.value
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
            Label { text: "Bildirim büyüklük eşiği (M):" }
            SpinBox {
                id: magSpin
                from: 3
                to: 8
                stepSize: 1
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
        }

        Item { Layout.fillHeight: true }
    }
}
