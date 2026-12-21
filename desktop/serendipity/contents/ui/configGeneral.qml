import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Item {
    id: cfgRoot

    property bool cfg_showCoordinates: true
    property bool cfg_showAttribution: true
    property int cfg_cardOpacity: 92

    ColumnLayout {
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 10

        Controls.Label {
            text: "Zethropol Kör Uçuş — Görünüm Ayarları"
            font.bold: true
        }

        Controls.CheckBox {
            text: "Uydu görüntüsü üzerinde koordinatları göster"
            checked: cfgRoot.cfg_showCoordinates
            onToggled: cfgRoot.cfg_showCoordinates = checked
        }

        Controls.CheckBox {
            text: "Görüntü kaynağı ve atıf bilgisini göster"
            checked: cfgRoot.cfg_showAttribution
            onToggled: cfgRoot.cfg_showAttribution = checked
        }

        Controls.Label {
            text: "Kart opaklığı (%" + cfgRoot.cfg_cardOpacity + "):"
        }

        Controls.Slider {
            objectName: "configCardOpacitySlider"
            Layout.fillWidth: true
            from: 15
            to: 100
            stepSize: 5
            value: cfgRoot.cfg_cardOpacity
            onMoved: cfgRoot.cfg_cardOpacity = Math.round(value)
        }
    }
}
