import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM

KCM.SimpleKCM {
    id: page
    property alias cfg_updateInterval: intervalSpin.value
    property alias cfg_backgroundOpacity: opacitySlider.value
    property alias cfg_scalePercent: scaleSlider.value
    property alias cfg_cryptoCurrency: cryptoCombo.currentIndex

    Kirigami.FormLayout {
        QQC2.SpinBox {
            id: intervalSpin
            Kirigami.FormData.label: "Güncelleme aralığı (sn):"
            from: 10; to: 3600; stepSize: 10; editable: true
        }
        RowLayout {
            Kirigami.FormData.label: "Arka plan opaklığı:"
            QQC2.Slider { id: opacitySlider; from: 0; to: 100; stepSize: 1; Layout.preferredWidth: Kirigami.Units.gridUnit * 12 }
            QQC2.Label { text: Math.round(opacitySlider.value) + "%" }
        }
        RowLayout {
            Kirigami.FormData.label: "Yazı/ölçek çarpanı:"
            QQC2.Slider { id: scaleSlider; from: 80; to: 150; stepSize: 5; Layout.preferredWidth: Kirigami.Units.gridUnit * 12 }
            QQC2.Label { text: Math.round(scaleSlider.value) + "%" }
        }
        QQC2.ComboBox {
            id: cryptoCombo
            Kirigami.FormData.label: "Kripto görünümü:"
            model: ["USD", "TRY", "USD ve TRY"]
        }
    }
}
