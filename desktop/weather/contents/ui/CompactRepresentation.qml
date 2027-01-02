import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: compactRoot

    required property var weatherClient
    signal toggleRequested()

    function thermalColor(tempC) {
        var t = Number(tempC)
        if (!Number.isFinite(t))
            return Qt.color("#00E5FF")
        if (t <= 0) return Qt.color("#B8D8FF")
        if (t < 5) return Qt.color("#00E5FF")
        if (t < 16) return Qt.color("#2979FF")
        if (t < 24) return Qt.color("#7C4DFF")
        if (t < 30) return Qt.color("#FFB300")
        return Qt.color("#FF1744")
    }

    readonly property color thermalAccent: (compactRoot.weatherClient && compactRoot.weatherClient.hasData)
        ? compactRoot.thermalColor(compactRoot.weatherClient.temperatureC)
        : Kirigami.Theme.highlightColor

    implicitWidth: pillRow.implicitWidth + 16
    implicitHeight: Math.max(28, pillRow.implicitHeight + 6)
    Layout.minimumWidth: pillRow.implicitWidth + 12
    Layout.preferredWidth: pillRow.implicitWidth + 16
    Layout.minimumHeight: 24
    Layout.fillHeight: true

    Rectangle {
        anchors.fill: parent
        anchors.margins: 2
        radius: 10
        border.width: 1
        border.color: compactMouse.containsMouse
            ? compactRoot.thermalAccent
            : Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.55)

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop {
                position: 0.0
                color: compactMouse.containsMouse
                    ? Qt.lighter(Kirigami.Theme.alternateBackgroundColor, 1.15)
                    : Kirigami.Theme.alternateBackgroundColor
            }
            GradientStop { position: 1.0; color: Kirigami.Theme.backgroundColor }
        }

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            height: 1
            color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.16)
        }

        // Dynamic bottom thermal neon bar
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            anchors.bottomMargin: 1
            height: 2
            radius: 1
            color: compactRoot.thermalAccent
            opacity: compactMouse.containsMouse ? 0.95 : 0.7
        }

        RowLayout {
            id: pillRow
            anchors.centerIn: parent
            spacing: 6

            Kirigami.Icon {
                objectName: "compactWeatherIcon"
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                source: compactRoot.weatherClient ? compactRoot.weatherClient.conditionIcon : "weather-clear"
                fallback: "weather-clouds"
            }

            Controls.Label {
                objectName: "compactTempLabel"
                text: (compactRoot.weatherClient && compactRoot.weatherClient.hasData)
                    ? (Math.round(compactRoot.weatherClient.temperatureC) + "°")
                    : "—°"
                color: Kirigami.Theme.textColor
                font.pixelSize: 13
                font.bold: true
                style: Text.Outline
                styleColor: Qt.rgba(Kirigami.Theme.backgroundColor.r, Kirigami.Theme.backgroundColor.g, Kirigami.Theme.backgroundColor.b, 0.72)
            }

            Rectangle {
                visible: compactRoot.weatherClient ? compactRoot.weatherClient.offlineCache : false
                width: 6
                height: 6
                radius: 3
                color: "#FFD740"
            }
        }
    }

    MouseArea {
        id: compactMouse
        objectName: "compactClickArea"
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: compactRoot.toggleRequested()
    }

    Controls.ToolTip.visible: compactMouse.containsMouse
    Controls.ToolTip.delay: 450
    Controls.ToolTip.text: {
        if (!compactRoot.weatherClient)
            return "Zethropol Hava Durumu"
        if (!compactRoot.weatherClient.hasData)
            return compactRoot.weatherClient.locationName + " — Veri yükleniyor..."
        var line = compactRoot.weatherClient.locationName + ": "
            + Math.round(compactRoot.weatherClient.temperatureC) + "°C, "
            + compactRoot.weatherClient.conditionText
            + " (Hissedilen " + Math.round(compactRoot.weatherClient.apparentTemperatureC) + "°C)"
        if (compactRoot.weatherClient.offlineCache)
            line += " • " + compactRoot.weatherClient.offlineBadgeText
        return line
    }
}
