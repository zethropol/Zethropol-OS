import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: configPage

    property alias cfg_desktopOpacity: desktopOpacitySpin.value
    property alias cfg_popupOpacity: popupOpacitySpin.value
    property alias cfg_useCustomGlassBackground: customBgCheck.checked
    property alias cfg_hideMissingPaths: hideMissingCheck.checked
    property string cfg_scalingProfile: "auto"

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

        CheckBox {
            id: hideMissingCheck
            text: "Diskte mevcut olmayan yolları gizle"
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

        RowLayout {
            spacing: 10
            Label {
                text: "Boyutlandırma profili (1366x768 uyumu):"
            }
            ComboBox {
                id: scalingProfileCombo
                model: ["auto", "compact", "standard"]
                currentIndex: Math.max(0, model.indexOf(configPage.cfg_scalingProfile))
                onActivated: configPage.cfg_scalingProfile = currentText
            }
        }
    }
}
