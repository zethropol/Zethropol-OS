import QtQuick
import QtQuick.Layouts

Rectangle {
    id: logoutRoot
    color: Qt.rgba(5 / 255, 8 / 255, 24 / 255, 0.92)

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 16

        Image {
            Layout.alignment: Qt.AlignHCenter
            source: "../splash/images/Zethropol-splash.png"
            fillMode: Image.PreserveAspectFit
            Layout.preferredWidth: 260
            Layout.preferredHeight: 160
            smooth: true
        }

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: "Zethropol OS Oturumu Kapatılıyor..."
            color: "#FFFFFF"
            font.pixelSize: 18
            font.bold: true
        }

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: "Lütfen bekleyin"
            color: "#B8D8FF"
            font.pixelSize: 13
        }
    }
}
