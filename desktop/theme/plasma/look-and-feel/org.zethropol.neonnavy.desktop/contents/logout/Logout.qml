import QtQuick
import QtQuick.Layouts

Rectangle {
    id: logoutRoot
    color: Qt.rgba(5 / 255, 10 / 255, 24 / 255, 0.92)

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
            color: "#F5F8FC"
            font.pixelSize: 18
            font.bold: true
        }

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: "Lütfen bekleyin"
            color: "#C2CBD6"
            font.pixelSize: 13
        }
    }
}
