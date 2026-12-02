import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: fullRoot

    required property var launcherModel
    property bool isDesktopCard: true
    property real surfaceOpacity: 0.92
    property bool autoFitScale: true
    property real scaleFactor: 1.0
    property real textScale: 1.0

    WidgetScalingHelper {
        id: scaling
        widgetId: "quick-launch"
        availableWidth: fullRoot.width
        availableHeight: fullRoot.height
        autoFit: fullRoot.autoFitScale
        userScaleMultiplier: fullRoot.scaleFactor
        textScale: fullRoot.textScale
    }

    property string pendingRemoveId: ""
    property string pendingRemoveName: ""

    implicitWidth: scaling.preferredWidth
    implicitHeight: scaling.preferredHeight
    Layout.minimumWidth: scaling.minWidth
    Layout.minimumHeight: scaling.minHeight
    Layout.preferredWidth: scaling.preferredWidth
    Layout.preferredHeight: scaling.preferredHeight

    function requestRemoveFavorite(itemId, itemName) {
        pendingRemoveId = itemId
        pendingRemoveName = itemName || itemId
        confirmRemoveDialog.open()
    }

    Rectangle {
        anchors.fill: parent
        radius: 16
        clip: true
        color: Qt.rgba(5 / 255, 8 / 255, 24 / 255, Math.max(0.45, Math.min(1.0, fullRoot.surfaceOpacity)))
        border.width: 1
        border.color: "#1F3370"

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: scaling.cardPadding
            spacing: scaling.itemSpacing

            // Header bar
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: headerRow.implicitHeight + 16
                radius: 12
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"

                RowLayout {
                    id: headerRow
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 10

                    Rectangle {
                        width: 34
                        height: 34
                        radius: 9
                        border.width: 1
                        border.color: Qt.rgba(1, 1, 1, 0.45)
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: "#00E5FF" }
                            GradientStop { position: 1.0; color: "#7C4DFF" }
                        }
                        Text {
                            anchors.centerIn: parent
                            text: "⚡"
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            text: "Zethropol Hızlı Başlat"
                            textFormat: Text.PlainText
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Text {
                            objectName: "quickLaunchStatsLabel"
                            text: "Favori: " + (fullRoot.launcherModel ? fullRoot.launcherModel.favoritesCount : 0)
                                  + "  •  Yüklü: " + (fullRoot.launcherModel ? fullRoot.launcherModel.installedCount : 0)
                            textFormat: Text.PlainText
                            color: "#B8D8FF"
                            font.pixelSize: 11
                        }
                    }

                    ZethropolButton {
                        objectName: "rescanAppsButton"
                        text: "Yenile"
                        tone: "secondary"
                        onClicked: if (fullRoot.launcherModel) fullRoot.launcherModel.rescanApplications()
                    }

                    ZethropolButton {
                        objectName: "addCustomLauncherButton"
                        text: "+ Özel Başlatıcı"
                        tone: "primary"
                        onClicked: {
                            customNameInput.text = ""
                            customExecInput.text = ""
                            customDescInput.text = ""
                            customPinCheck.checked = false
                            customErrorText.text = ""
                            customLauncherDialog.open()
                            customNameInput.forceActiveFocus()
                        }
                    }
                }
            }

            // Mode Tabs & Instant Search
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ZethropolButton {
                    objectName: "tabFavoritesButton"
                    text: "Favoriler (" + (fullRoot.launcherModel ? fullRoot.launcherModel.favoritesCount : 0) + ")"
                    checkable: true
                    checked: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                    onClicked: if (fullRoot.launcherModel) fullRoot.launcherModel.viewMode = "favorites"
                }

                ZethropolButton {
                    objectName: "tabAllAppsButton"
                    text: "Tüm Uygulamalar"
                    checkable: true
                    checked: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "all"
                    onClicked: if (fullRoot.launcherModel) fullRoot.launcherModel.viewMode = "all"
                }

                Item { Layout.fillWidth: true }

                TextField {
                    id: searchLauncherInput
                    objectName: "searchLauncherInput"
                    Layout.preferredWidth: 210
                    placeholderText: "Uygulama veya komut ara..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 12
                    padding: 7
                    text: fullRoot.launcherModel ? fullRoot.launcherModel.searchQuery : ""
                    onTextChanged: if (fullRoot.launcherModel) fullRoot.launcherModel.searchQuery = text
                    background: Rectangle {
                        radius: 8
                        color: "#0A1030"
                        border.width: 1
                        border.color: searchLauncherInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }
            }

            // Status / Error banners
            Rectangle {
                visible: fullRoot.launcherModel && fullRoot.launcherModel.lastError.length > 0
                Layout.fillWidth: true
                implicitHeight: errTxt.implicitHeight + 10
                radius: 8
                color: "#361233"
                border.width: 1
                border.color: "#FF4D8D"
                Text {
                    id: errTxt
                    anchors.fill: parent
                    anchors.margins: 5
                    text: fullRoot.launcherModel ? fullRoot.launcherModel.lastError : ""
                    textFormat: Text.PlainText
                    color: "#FFFFFF"
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
            }

            // Launcher Cards List
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"
                clip: true

                ListView {
                    id: launcherListView
                    objectName: "launcherListView"
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8
                    clip: true
                    model: fullRoot.launcherModel

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }

                    delegate: Rectangle {
                        id: appCard
                        required property int index
                        required property string itemId
                        required property string name
                        required property string description
                        required property string execCommand
                        required property string iconName
                        required property bool isCustom
                        required property bool isFavorite
                        required property bool pinned

                        width: launcherListView.width
                        implicitHeight: cardRow.implicitHeight + 16
                        radius: 10
                        color: cardHover.hovered ? "#121E52" : "#070C24"
                        border.width: 1
                        border.color: appCard.pinned ? "#00E5FF" : (cardHover.hovered ? "#2979FF" : "#1F3370")

                        HoverHandler {
                            id: cardHover
                        }

                        RowLayout {
                            id: cardRow
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 10

                            // App emblem
                            Rectangle {
                                width: 36
                                height: 36
                                radius: 9
                                color: appCard.isCustom ? "#1B164F" : "#112457"
                                border.width: 1
                                border.color: appCard.pinned ? "#00E5FF" : (appCard.isCustom ? "#7C4DFF" : "#2979FF")

                                Text {
                                    anchors.centerIn: parent
                                    text: appCard.name.length > 0 ? appCard.name.charAt(0).toUpperCase() : "⚡"
                                    textFormat: Text.PlainText
                                    color: "#FFFFFF"
                                    font.pixelSize: 15
                                    font.bold: true
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Text {
                                        visible: appCard.pinned
                                        text: "★"
                                        color: "#00E5FF"
                                        font.pixelSize: 12
                                        font.bold: true
                                    }

                                    Text {
                                        objectName: "launcherName_" + appCard.index
                                        Layout.fillWidth: true
                                        text: appCard.name
                                        textFormat: Text.PlainText
                                        color: "#FFFFFF"
                                        font.pixelSize: 13
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }

                                    Rectangle {
                                        visible: appCard.isCustom
                                        radius: 5
                                        color: "#1B164F"
                                        border.width: 1
                                        border.color: "#7C4DFF"
                                        implicitWidth: customBadgeLbl.implicitWidth + 10
                                        implicitHeight: 18
                                        Text {
                                            id: customBadgeLbl
                                            anchors.centerIn: parent
                                            text: "Özel"
                                            textFormat: Text.PlainText
                                            color: "#E0D4FF"
                                            font.pixelSize: 10
                                            font.bold: true
                                        }
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: appCard.description.length > 0 ? appCard.description : appCard.execCommand
                                    textFormat: Text.PlainText
                                    color: "#B8D8FF"
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                            }

                            // Action Buttons
                            RowLayout {
                                spacing: 6

                                ZethropolButton {
                                    objectName: "launchButton_" + appCard.index
                                    text: "Başlat"
                                    tone: "primary"
                                    implicitHeight: 28
                                    leftPadding: 10
                                    rightPadding: 10
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.launchItem(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    objectName: "addFavButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "all"
                                    text: appCard.isFavorite ? "Favoride" : "Favori +"
                                    tone: appCard.isFavorite ? "primary" : "secondary"
                                    enabled: !appCard.isFavorite
                                    implicitHeight: 28
                                    leftPadding: 9
                                    rightPadding: 9
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.addFavoriteFromApp(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    objectName: "pinFavButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                                    text: appCard.pinned ? "Çöz" : "Sabitle"
                                    tone: appCard.pinned ? "primary" : "secondary"
                                    implicitHeight: 28
                                    leftPadding: 8
                                    rightPadding: 8
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.togglePinned(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    objectName: "moveUpButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                                    text: "↑"
                                    tone: "secondary"
                                    implicitWidth: 30
                                    implicitHeight: 28
                                    leftPadding: 4
                                    rightPadding: 4
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.moveFavoriteUp(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    objectName: "moveDownButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                                    text: "↓"
                                    tone: "secondary"
                                    implicitWidth: 30
                                    implicitHeight: 28
                                    leftPadding: 4
                                    rightPadding: 4
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.moveFavoriteDown(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    objectName: "removeFavButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                                    text: "Çıkar"
                                    tone: "danger"
                                    implicitHeight: 28
                                    leftPadding: 8
                                    rightPadding: 8
                                    onClicked: fullRoot.requestRemoveFavorite(appCard.itemId, appCard.name)
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    objectName: "emptyQuickLaunchBox"
                    anchors.centerIn: parent
                    visible: !fullRoot.launcherModel || fullRoot.launcherModel.filteredCount === 0
                    spacing: 8

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                            ? "Henüz favori başlatıcı eklenmedi"
                            : "Aramanızla eşleşen uygulama bulunamadı"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: 14
                        font.bold: true
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                            ? "'Tüm Uygulamalar' sekmesinden favori ekleyin veya '+ Özel Başlatıcı' oluşturun."
                            : "Arama metnini temizleyin veya 'Yenile' butonuna tıklayın."
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                    }
                }
            }

            // Footer launch feedback
            Text {
                objectName: "lastLaunchStatusLabel"
                visible: fullRoot.launcherModel && fullRoot.launcherModel.lastLaunchedName.length > 0
                Layout.fillWidth: true
                text: "Son başlatılan: " + (fullRoot.launcherModel ? fullRoot.launcherModel.lastLaunchedName : "")
                textFormat: Text.PlainText
                color: "#00E5FF"
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }
    }

    // Custom Launcher Creation Dialog
    Dialog {
        id: customLauncherDialog
        objectName: "customLauncherDialog"
        modal: true
        anchors.centerIn: parent
        width: Math.min(430, fullRoot.width - 36)
        padding: 18

        background: Rectangle {
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#2979FF"
        }

        header: Item {
            implicitHeight: 42
            Text {
                anchors.left: parent.left
                anchors.leftMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                text: "Özel Başlatıcı Ekle"
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: 15
                font.bold: true
            }
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: "#1F3370"
            }
        }

        contentItem: ColumnLayout {
            spacing: 10

            Label {
                text: "Başlatıcı Adı *"
                color: "#B8D8FF"
                font.pixelSize: 12
                font.bold: true
            }

            TextField {
                id: customNameInput
                objectName: "customNameInput"
                Layout.fillWidth: true
                placeholderText: "Örn: Terminal, Sistem Güncelleme"
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: 13
                padding: 8
                background: Rectangle {
                    radius: 8
                    color: "#050818"
                    border.width: 1
                    border.color: customNameInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            Label {
                text: "Komut *"
                color: "#B8D8FF"
                font.pixelSize: 12
                font.bold: true
            }

            TextField {
                id: customExecInput
                objectName: "customExecInput"
                Layout.fillWidth: true
                placeholderText: "Örn: konsole --workdir ~"
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: 13
                padding: 8
                background: Rectangle {
                    radius: 8
                    color: "#050818"
                    border.width: 1
                    border.color: customExecInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            Label {
                text: "Açıklama (İsteğe Bağlı)"
                color: "#B8D8FF"
                font.pixelSize: 12
                font.bold: true
            }

            TextField {
                id: customDescInput
                objectName: "customDescInput"
                Layout.fillWidth: true
                placeholderText: "Kısa açıklama..."
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: 13
                padding: 8
                background: Rectangle {
                    radius: 8
                    color: "#050818"
                    border.width: 1
                    border.color: customDescInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            CheckBox {
                id: customPinCheck
                objectName: "customPinCheck"
                text: "Üstte sabitlenmiş olarak ekle"
                contentItem: Text {
                    leftPadding: customPinCheck.indicator.width + customPinCheck.spacing
                    text: customPinCheck.text
                    color: "#FFFFFF"
                    font.pixelSize: 12
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Text {
                id: customErrorText
                visible: text.length > 0
                color: "#FF6B9D"
                font.pixelSize: 11
                font.bold: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }

                ZethropolButton {
                    objectName: "customCancelButton"
                    text: "Vazgeç"
                    tone: "secondary"
                    onClicked: customLauncherDialog.close()
                }

                ZethropolButton {
                    objectName: "customSaveButton"
                    text: "Favorilere Ekle"
                    tone: "primary"
                    onClicked: {
                        const n = customNameInput.text.trim()
                        const cmd = customExecInput.text.trim()
                        if (n.length === 0 || cmd.length === 0) {
                            customErrorText.text = "Lütfen ad ve komut alanlarını doldurun."
                            return
                        }
                        if (fullRoot.launcherModel) {
                            const created = fullRoot.launcherModel.addCustomLauncher(
                                n, cmd, customDescInput.text.trim(), "system-run", customPinCheck.checked)
                            if (created.length > 0) {
                                fullRoot.launcherModel.viewMode = "favorites"
                                customLauncherDialog.close()
                            } else {
                                customErrorText.text = fullRoot.launcherModel.lastError
                            }
                        }
                    }
                }
            }
        }
    }

    // Remove Favorite Confirmation Dialog
    Dialog {
        id: confirmRemoveDialog
        objectName: "confirmRemoveFavDialog"
        modal: true
        anchors.centerIn: parent
        width: Math.min(390, fullRoot.width - 36)
        padding: 18

        background: Rectangle {
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#7C4DFF"
        }

        header: Item {
            implicitHeight: 40
            Text {
                anchors.left: parent.left
                anchors.leftMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                text: "Favoriden Çıkar"
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: 15
                font.bold: true
            }
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: "#1F3370"
            }
        }

        contentItem: ColumnLayout {
            spacing: 14

            Text {
                objectName: "confirmRemoveFavMessage"
                Layout.fillWidth: true
                text: "\"" + fullRoot.pendingRemoveName + "\" favorilerden çıkarılacak. Devam etmek istiyor musunuz?"
                textFormat: Text.PlainText
                color: "#B8D8FF"
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }

                ZethropolButton {
                    objectName: "confirmRemoveFavCancelButton"
                    text: "İptal"
                    tone: "secondary"
                    onClicked: confirmRemoveDialog.close()
                }

                ZethropolButton {
                    objectName: "confirmRemoveFavAcceptButton"
                    text: "Çıkar"
                    tone: "danger"
                    onClicked: {
                        const target = fullRoot.pendingRemoveId
                        confirmRemoveDialog.close()
                        if (fullRoot.launcherModel && target.length > 0) {
                            fullRoot.launcherModel.removeFavorite(target)
                        }
                    }
                }
            }
        }
    }
}
