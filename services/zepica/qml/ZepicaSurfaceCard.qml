import QtQuick
import QtQuick.Layouts

Rectangle {
    id: card

    property string title: ""
    property bool secondary: false
    property int contentPadding: ZepicaTheme.spacingMd
    default property alias content: contentContainer.data

    radius: ZepicaTheme.radiusLg
    color: secondary ? ZepicaTheme.bgSurfaceSecondary : ZepicaTheme.bgSurface
    border.width: 1
    border.color: hoverArea.containsMouse ? ZepicaTheme.borderStrong : ZepicaTheme.borderSubtle

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        hoverEnabled: true
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: card.contentPadding
        spacing: ZepicaTheme.spacingSm

        Text {
            visible: card.title.length > 0
            text: card.title
            textFormat: Text.PlainText
            color: ZepicaTheme.textPrimary
            font.pixelSize: 13
            font.bold: true
            elide: Text.ElideRight
            Layout.fillWidth: true
        }

        Item {
            id: contentContainer
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
