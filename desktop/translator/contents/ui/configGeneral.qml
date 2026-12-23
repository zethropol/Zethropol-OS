import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.FormLayout {
    id: page

    property alias cfg_preferLocal: preferLocalCheck.checked
    property alias cfg_localEndpoint: localEndpointField.text
    property alias cfg_localTimeoutMs: localTimeoutSpin.value
    property alias cfg_defaultSourceLang: sourceLangField.text
    property alias cfg_defaultTargetLang: targetLangField.text
    property alias cfg_cardOpacity: cardOpacitySpin.value

    Controls.CheckBox {
        id: preferLocalCheck
        Kirigami.FormData.label: "Hibrit mod:"
        text: "Önce yerel çeviri sunucusunu dene (yoksa çevrimiçi API)"
    }

    Controls.TextField {
        id: localEndpointField
        Kirigami.FormData.label: "Yerel uç nokta:"
        placeholderText: "http://127.0.0.1:5000/translate"
        enabled: preferLocalCheck.checked
        Layout.fillWidth: true
    }

    Controls.SpinBox {
        id: localTimeoutSpin
        Kirigami.FormData.label: "Yerel zaman aşımı (ms):"
        from: 400
        to: 10000
        stepSize: 100
        enabled: preferLocalCheck.checked
    }

    Controls.TextField {
        id: sourceLangField
        Kirigami.FormData.label: "Varsayılan kaynak dil:"
        placeholderText: "auto, en, tr, de..."
    }

    Controls.TextField {
        id: targetLangField
        Kirigami.FormData.label: "Varsayılan hedef dil:"
        placeholderText: "tr, en, de..."
    }

    Controls.SpinBox {
        id: cardOpacitySpin
        Kirigami.FormData.label: "Kart opaklığı (%):"
        from: 20
        to: 100
        stepSize: 2
    }
}
