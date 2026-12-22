pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: sidebar
    color: "#0B132B"
    clip: true

    readonly property bool searchFocused: searchInput.activeFocus

    signal requestCollapse()
    signal requestOpenImport()
    signal requestMiniMode()
    signal requestRemoveChannel(string channelId, string channelName)

    // Left vertical divider
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: 1
        color: "#253653"
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10

        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: "Kanallar"
                color: "#F5F8FC"
                font.pixelSize: 17
                font.bold: true
            }

            Rectangle {
                radius: 9
                color: "#111D3E"
                border.color: "#253653"
                border.width: 1
                implicitWidth: countLbl.implicitWidth + 14
                implicitHeight: 22

                Label {
                    id: countLbl
                    anchors.centerIn: parent
                    text: ChannelBridge.filteredChannelCount + " / " + ChannelBridge.totalChannelCount
                    color: "#48A8FF"
                    font.pixelSize: 11
                    font.bold: true
                }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                radius: 8
                gradient: Gradient {
                    GradientStop { position: 0.0; color: addSrcMouse.containsMouse ? "#00E5FF" : "#F5F8FC" }
                    GradientStop { position: 1.0; color: addSrcMouse.containsMouse ? "#2979FF" : "#DCE3EB" }
                }
                border.color: "#00E5FF"
                border.width: 1
                implicitWidth: addSrcLbl.implicitWidth + 14
                implicitHeight: 28

                Label {
                    id: addSrcLbl
                    anchors.centerIn: parent
                    text: "+ Kaynak"
                    color: "#0B132B"
                    font.pixelSize: 11
                    font.bold: true
                }

                MouseArea {
                    id: addSrcMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: sidebar.requestOpenImport()
                }
            }

            Rectangle {
                radius: 7
                color: collapseMouse.containsMouse ? "#1B2A4A" : "#111D3E"
                border.color: "#253653"
                border.width: 1
                implicitWidth: 28
                implicitHeight: 28

                Label {
                    anchors.centerIn: parent
                    text: "⟩"
                    color: "#AEB8C5"
                    font.pixelSize: 13
                    font.bold: true
                }

                MouseArea {
                    id: collapseMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: sidebar.requestCollapse()
                }
            }
        }

        // Fast channel search
        TextField {
            id: searchInput
            objectName: "channelSearchField"
            Layout.fillWidth: true
            implicitHeight: 36
            placeholderText: "Kanal ara (ad, kategori veya numara)..."
            placeholderTextColor: "#64748b"
            color: "#F5F8FC"
            font.pixelSize: 13
            leftPadding: 12
            rightPadding: clearSearchBtn.visible ? 30 : 12
            text: ChannelBridge.searchQuery
            onTextEdited: ChannelBridge.searchQuery = text

            background: Rectangle {
                radius: 9
                color: "#111927"
                border.color: searchInput.activeFocus ? "#2979FF" : "#263348"
                border.width: 1
            }

            Rectangle {
                id: clearSearchBtn
                visible: searchInput.text.length > 0
                anchors.right: parent.right
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                width: 22
                height: 22
                radius: 11
                color: clearMouse.containsMouse ? "#29384e" : "transparent"

                Label {
                    anchors.centerIn: parent
                    text: "×"
                    color: "#94a3b8"
                    font.pixelSize: 14
                }

                MouseArea {
                    id: clearMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        searchInput.text = ""
                        ChannelBridge.searchQuery = ""
                    }
                }
            }
        }

        // Media Type segmented filter (Tümü / TV / Radyo)
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: [
                    { key: "all", label: "Tümü", count: ChannelBridge.totalChannelCount },
                    { key: "tv", label: "TV", count: ChannelBridge.tvChannelCount },
                    { key: "radio", label: "Radyo", count: ChannelBridge.radioChannelCount }
                ]

                Rectangle {
                    id: mediaTab
                    required property var modelData
                    readonly property bool isSelected: ChannelBridge.selectedMediaType === modelData.key
                    objectName: "mediaTypeTab_" + modelData.key
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
                    radius: 8
                    gradient: Gradient {
                        GradientStop {
                            position: 0.0
                            color: mediaTab.isSelected
                                ? "#F5F8FC"
                                : (mediaTabMouse.containsMouse ? "#152557" : "#0C153B")
                        }
                        GradientStop {
                            position: 1.0
                            color: mediaTab.isSelected
                                ? "#DCE3EB"
                                : (mediaTabMouse.containsMouse ? "#0F1D48" : "#080F2C")
                        }
                    }
                    border.color: isSelected
                        ? "#00E5FF"
                        : (mediaTabMouse.containsMouse ? "#2979FF" : "#1c2d61")
                    border.width: 1

                    Label {
                        anchors.centerIn: parent
                        text: mediaTab.modelData.label + " (" + mediaTab.modelData.count + ")"
                        color: mediaTab.isSelected ? "#0B132B" : "#B8D8FF"
                        font.pixelSize: 11
                        font.bold: mediaTab.isSelected
                    }

                    MouseArea {
                        id: mediaTabMouse
                        objectName: "mediaTypeTabMouseArea_" + mediaTab.modelData.key
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ChannelBridge.selectedMediaType = mediaTab.modelData.key
                    }
                }
            }
        }

        // Category & Favorite filter chips (overflow-safe horizontal strip with mouse wheel & ‹/› arrows)
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            spacing: 4

            Rectangle {
                id: catLeftBtn
                readonly property bool canScrollLeft: catFlickable.contentX > 2
                visible: catFlickable.contentWidth > catFlickable.width + 2
                Layout.preferredWidth: 22
                Layout.preferredHeight: 28
                radius: 7
                color: canScrollLeft
                    ? (catLeftMouse.containsMouse ? "#1B2A4A" : "#141d2c")
                    : "#0f1623"
                border.color: canScrollLeft ? "#263348" : "#1a2333"
                border.width: 1
                opacity: canScrollLeft ? 1.0 : 0.45

                Label {
                    anchors.centerIn: parent
                    text: "‹"
                    color: "#AEB8C5"
                    font.pixelSize: 14
                    font.bold: true
                }

                MouseArea {
                    id: catLeftMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: catLeftBtn.canScrollLeft
                    cursorShape: catLeftBtn.canScrollLeft ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: catFlickable.scrollBy(-140)
                }
            }

            Flickable {
                id: catFlickable
                objectName: "categoryChipsFlickable"
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                contentWidth: Math.max(width, catRow.implicitWidth + 4)
                contentHeight: 34
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.HorizontalFlick

                function scrollBy(delta) {
                    var maxX = Math.max(0, contentWidth - width)
                    contentX = Math.max(0, Math.min(maxX, contentX + delta))
                }

                Behavior on contentX {
                    NumberAnimation { duration: 140; easing.type: Easing.OutCubic }
                }

                WheelHandler {
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    onWheel: function(wheel) {
                        var delta = wheel.angleDelta.x !== 0 ? -wheel.angleDelta.x : -wheel.angleDelta.y
                        catFlickable.scrollBy(delta * 0.8)
                    }
                }

                Row {
                    id: catRow
                    spacing: 6
                    anchors.verticalCenter: parent.verticalCenter
                    leftPadding: 2
                    rightPadding: 2

                    Repeater {
                        model: ChannelBridge.categories

                        Rectangle {
                            id: chipItem
                            required property string modelData
                            readonly property bool isSelected: ChannelBridge.selectedCategory === chipItem.modelData
                            radius: 14
                            height: 28
                            width: chipLbl.implicitWidth + 20
                            color: chipItem.isSelected
                                ? "#2979FF"
                                : (chipMouse.containsMouse ? "#1d2b40" : "#141d2c")
                            border.color: chipItem.isSelected
                                ? "#60b0ff"
                                : (chipMouse.containsMouse ? "#2979FF" : "#263348")
                            border.width: 1

                            Label {
                                id: chipLbl
                                anchors.centerIn: parent
                                text: chipItem.modelData === "Favoriler" ? "★ Favoriler" : chipItem.modelData
                                color: chipItem.isSelected ? "#ffffff" : "#AEB8C5"
                                font.pixelSize: 11
                                font.bold: chipItem.isSelected
                            }

                            MouseArea {
                                id: chipMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ChannelBridge.selectedCategory = chipItem.modelData
                            }
                        }
                    }
                }
            }

            Rectangle {
                id: catRightBtn
                readonly property bool canScrollRight: catFlickable.contentX < (catFlickable.contentWidth - catFlickable.width - 2)
                visible: catFlickable.contentWidth > catFlickable.width + 2
                Layout.preferredWidth: 22
                Layout.preferredHeight: 28
                radius: 7
                color: canScrollRight
                    ? (catRightMouse.containsMouse ? "#1B2A4A" : "#141d2c")
                    : "#0f1623"
                border.color: canScrollRight ? "#263348" : "#1a2333"
                border.width: 1
                opacity: canScrollRight ? 1.0 : 0.45

                Label {
                    anchors.centerIn: parent
                    text: "›"
                    color: "#AEB8C5"
                    font.pixelSize: 14
                    font.bold: true
                }

                MouseArea {
                    id: catRightMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: catRightBtn.canScrollRight
                    cursorShape: catRightBtn.canScrollRight ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: catFlickable.scrollBy(140)
                }
            }
        }

        // Interactive single-click + hover channel list
        ListView {
            id: channelList
            objectName: "channelListView"
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 6
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: ChannelBridge

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            delegate: Rectangle {
                id: rowItem
                objectName: "channelRow_" + index
                width: channelList.width
                height: 62
                radius: 11

                required property int index
                required property string channelId
                required property int channelNumber
                required property string channelName
                required property string channelGroup
                required property string mediaType
                required property bool isRadio
                required property string logoUrl
                required property string streamUrl
                required property string tvgId
                required property bool favorite
                required property bool active

                readonly property bool hovered: rowMouseArea.containsMouse

                color: active
                    ? (hovered ? "#172d63" : "#0f1e47")
                    : (hovered ? "#111c40" : "#111D3E")
                border.color: active
                    ? (isRadio ? "#00E5FF" : "#2979FF")
                    : (hovered ? "#8000E5FF" : "#192854")
                border.width: active ? 1.5 : 1

                Behavior on color { ColorAnimation { duration: 110 } }
                Behavior on border.color { ColorAnimation { duration: 110 } }

                // Active left accent indicator
                Rectangle {
                    visible: rowItem.active
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.margins: 8
                    width: 3
                    radius: 1.5
                    color: rowItem.isRadio ? "#00E5FF" : "#2979FF"
                }

                // Mandatory full-row hover + single-click MouseArea (Qt.PointingHandCursor)
                MouseArea {
                    id: rowMouseArea
                    objectName: "channelRowMouseArea_" + rowItem.index
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: ChannelBridge.selectChannel(rowItem.index)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    spacing: 6

                    // Channel number
                    Label {
                        text: rowItem.channelNumber < 10
                            ? ("0" + rowItem.channelNumber)
                            : String(rowItem.channelNumber)
                        color: rowItem.active ? "#00E5FF" : "#7e9ad4"
                        font.pixelSize: 12
                        font.bold: true
                        Layout.preferredWidth: 22
                        horizontalAlignment: Text.AlignHCenter
                    }

                    // Logo / Monogram avatar
                    Rectangle {
                        Layout.preferredWidth: 38
                        Layout.preferredHeight: 38
                        radius: 9
                        color: rowItem.active ? "#152b63" : "#0B132B"
                        border.color: rowItem.active ? "#00E5FF" : (rowItem.isRadio ? "#2979FF" : "#1f346b")
                        border.width: 1
                        clip: true

                        Image {
                            id: logoImg
                            anchors.fill: parent
                            anchors.margins: 4
                            source: rowItem.logoUrl
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            cache: true
                            visible: status === Image.Ready && rowItem.logoUrl.length > 0
                        }

                        Label {
                            anchors.centerIn: parent
                            visible: !logoImg.visible
                            text: rowItem.isRadio
                                ? "♫"
                                : (rowItem.channelName.length > 0
                                    ? rowItem.channelName.substring(0, 2).toUpperCase()
                                    : "TV")
                            color: rowItem.isRadio ? "#00E5FF" : (rowItem.active ? "#FFFFFF" : "#B8D8FF")
                            font.pixelSize: rowItem.isRadio ? 16 : 12
                            font.bold: true
                        }
                    }

                    // Name + group
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Label {
                            Layout.fillWidth: true
                            text: rowItem.channelName
                            color: rowItem.active ? "#FFFFFF" : (rowItem.hovered ? "#FFFFFF" : "#E6F1FF")
                            font.pixelSize: 13
                            font.bold: rowItem.active || rowItem.hovered
                            elide: Text.ElideRight
                        }

                        RowLayout {
                            spacing: 6
                            Rectangle {
                                visible: rowItem.active
                                Layout.preferredWidth: 6
                                Layout.preferredHeight: 6
                                radius: 3
                                color: rowItem.isRadio ? "#00E5FF" : "#ef4444"
                            }
                            Rectangle {
                                visible: rowItem.isRadio
                                radius: 4
                                color: "#0E224D"
                                border.color: "#00E5FF"
                                border.width: 1
                                implicitWidth: radioTagLbl.implicitWidth + 8
                                implicitHeight: 15

                                Label {
                                    id: radioTagLbl
                                    anchors.centerIn: parent
                                    text: "♫ RADYO"
                                    color: "#00E5FF"
                                    font.pixelSize: 9
                                    font.bold: true
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                text: rowItem.active
                                    ? ("Yayında • " + rowItem.channelGroup)
                                    : rowItem.channelGroup
                                color: rowItem.active ? "#00E5FF" : "#B8D8FF"
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }
                    }

                    // Favorite toggle button (layered above rowMouseArea)
                    Rectangle {
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                        radius: 6
                        color: favMouse.containsMouse ? "#1b2e66" : "transparent"

                        Label {
                            anchors.centerIn: parent
                            text: rowItem.favorite ? "★" : "☆"
                            color: rowItem.favorite ? "#fbbf24" : (favMouse.containsMouse ? "#FFFFFF" : "#7e9ad4")
                            font.pixelSize: 14
                        }

                        MouseArea {
                            id: favMouse
                            objectName: "channelFavMouseArea_" + rowItem.index
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: ChannelBridge.toggleFavorite(rowItem.channelId)
                        }
                    }

                    // Remove / hide channel button (layered above rowMouseArea)
                    Rectangle {
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                        radius: 6
                        color: remMouse.containsMouse ? "#4c1d29" : "#121b3d"
                        border.color: remMouse.containsMouse ? "#fb7185" : "#24356b"
                        border.width: 1

                        Label {
                            anchors.centerIn: parent
                            text: "×"
                            color: remMouse.containsMouse ? "#ffe4e6" : "#B8D8FF"
                            font.pixelSize: 14
                            font.bold: true
                        }

                        MouseArea {
                            id: remMouse
                            objectName: "channelRemoveMouseArea_" + rowItem.index
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: sidebar.requestRemoveChannel(rowItem.channelId, rowItem.channelName)
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 32
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: channelList.count === 0
                text: ChannelBridge.selectedCategory === "Favoriler"
                    ? "Henüz favori kanal eklenmedi."
                    : "Arama ölçütüne uyan kanal bulunamadı."
                color: "#64748b"
                font.pixelSize: 13
            }
        }

        // Subtle status footer + restore hidden channels action
        RowLayout {
            Layout.fillWidth: true
            visible: ChannelBridge.statusMessage.length > 0 || ChannelBridge.hiddenChannelCount > 0
            spacing: 6

            Label {
                Layout.fillWidth: true
                visible: ChannelBridge.statusMessage.length > 0
                text: ChannelBridge.statusMessage
                color: "#B8D8FF"
                font.pixelSize: 11
                elide: Text.ElideRight
            }

            Rectangle {
                visible: ChannelBridge.hiddenChannelCount > 0
                radius: 6
                color: restoreMouse.containsMouse ? "#1b2e66" : "#111D3E"
                border.color: "#2979FF"
                border.width: 1
                implicitWidth: restoreLbl.implicitWidth + 12
                implicitHeight: 22

                Label {
                    id: restoreLbl
                    anchors.centerIn: parent
                    text: "Gizlenenleri Geri Al (" + ChannelBridge.hiddenChannelCount + ")"
                    color: "#00E5FF"
                    font.pixelSize: 10
                    font.bold: true
                }

                MouseArea {
                    id: restoreMouse
                    objectName: "restoreHiddenChannelsMouseArea"
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: ChannelBridge.restoreHiddenChannels()
                }
            }
        }
    }
}
