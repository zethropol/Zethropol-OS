import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: fullRoot

    required property var launcherModel
    property bool isDesktopCard: true
    property real surfaceOpacity: 0.92
    readonly property real clampedOpacity: Math.max(0.45, Math.min(1.0, surfaceOpacity))
    readonly property color themeBgBase: Kirigami.Theme.backgroundColor
    readonly property color themeBgSurface: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeTextMain: Kirigami.Theme.textColor
    readonly property color themeTextMuted: Kirigami.Theme.disabledTextColor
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
        radius: scaling.px(16, 3)
        clip: true
        color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, fullRoot.clampedOpacity)
        border.width: 1
        border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.45)
        layer.enabled: true
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowBlur: 0.68
            shadowVerticalOffset: 4
            shadowColor: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.28)
        }


        ColumnLayout {
            anchors.fill: parent
            anchors.margins: scaling.cardPadding
            spacing: scaling.itemSpacing

            // Header bar
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: headerRow.implicitHeight + scaling.px(16, 4)
                radius: scaling.px(12, 3)
                gradient: Gradient {
                    GradientStop { position: 0.0; color: fullRoot.themeBgSurface }
                    GradientStop { position: 1.0; color: fullRoot.themeBgBase }
                }
                border.width: 1
                border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.40)

                RowLayout {
                    id: headerRow
                    anchors.fill: parent
                    anchors.margins: scaling.px(8, 2)
                    spacing: scaling.px(10, 2)

                    Rectangle {
                        width: scaling.px(34, 14)
                        height: scaling.px(34, 14)
                        radius: scaling.px(9, 3)
                        border.width: 1
                        border.color: Qt.rgba(1, 1, 1, 0.35)
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: fullRoot.themeAccent }
                            GradientStop { position: 1.0; color: Qt.darker(fullRoot.themeAccent, 1.3) }
                        }
                        Text {
                            anchors.centerIn: parent
                            text: "⚡"
                            color: Kirigami.Theme.highlightedTextColor
                            font.pixelSize: scaling.sp(16, 7)
                            font.bold: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 1
                        Text {
                            text: "Zethropol Hızlı Başlat"
                            textFormat: Text.PlainText
                            color: fullRoot.themeTextMain
                            font.pixelSize: scaling.sp(16, 7)
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Text {
                            objectName: "quickLaunchStatsLabel"
                            text: "Favori: " + (fullRoot.launcherModel ? fullRoot.launcherModel.favoritesCount : 0)
                                  + "  •  Yüklü: " + (fullRoot.launcherModel ? fullRoot.launcherModel.installedCount : 0)
                            textFormat: Text.PlainText
                            color: fullRoot.themeTextMuted
                            font.pixelSize: scaling.sp(11, 7)
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ZethropolButton {
                        uiScale: scaling.effectiveScale
                        textScale: scaling.effectiveTextScale
                        objectName: "rescanAppsButton"
                        text: "Yenile"
                        tone: "secondary"
                        onClicked: if (fullRoot.launcherModel) fullRoot.launcherModel.rescanApplications()
                    }

                    ZethropolButton {
                        uiScale: scaling.effectiveScale
                        textScale: scaling.effectiveTextScale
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

            // Mode Tabs & Instant Search (wrapping Flow prevents overflow)
            Flow {
                Layout.fillWidth: true
                spacing: scaling.px(8, 2)

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "tabFavoritesButton"
                    text: "Favoriler (" + (fullRoot.launcherModel ? fullRoot.launcherModel.favoritesCount : 0) + ")"
                    checkable: true
                    checked: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                    onClicked: if (fullRoot.launcherModel) fullRoot.launcherModel.viewMode = "favorites"
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "tabAllAppsButton"
                    text: "Tüm Uygulamalar"
                    checkable: true
                    checked: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "all"
                    onClicked: if (fullRoot.launcherModel) fullRoot.launcherModel.viewMode = "all"
                }

                TextField {
                    id: searchLauncherInput
                    objectName: "searchLauncherInput"
                    width: Math.min(parent.width, scaling.px(210, 120))
                    placeholderText: "Uygulama veya komut ara..."
                    placeholderTextColor: fullRoot.themeTextMuted
                    color: fullRoot.themeTextMain
                    font.pixelSize: scaling.sp(12, 7)
                    padding: scaling.px(7, 2)
                    text: fullRoot.launcherModel ? fullRoot.launcherModel.searchQuery : ""
                    onTextChanged: if (fullRoot.launcherModel) fullRoot.launcherModel.searchQuery = text
                    background: Rectangle {
                        radius: scaling.px(8, 3)
                        color: fullRoot.themeBgBase
                        border.width: 1
                        border.color: searchLauncherInput.activeFocus ? fullRoot.themeAccent : Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)
                    }
                }
            }

            // Status / Error banners
            Rectangle {
                visible: fullRoot.launcherModel && fullRoot.launcherModel.lastError.length > 0
                Layout.fillWidth: true
                implicitHeight: errTxt.implicitHeight + scaling.px(10, 4)
                radius: scaling.px(8, 3)
                color: "#361233"
                border.width: 1
                border.color: "#FF4D8D"
                Text {
                    id: errTxt
                    anchors.fill: parent
                    anchors.margins: scaling.px(5, 2)
                    text: fullRoot.launcherModel ? fullRoot.launcherModel.lastError : ""
                    textFormat: Text.PlainText
                    color: "#FFFFFF"
                    font.pixelSize: scaling.sp(11, 7)
                    wrapMode: Text.WordWrap
                }
            }

            // Launcher Cards List
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: scaling.px(12, 3)
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"
                clip: true

                ListView {
                    id: launcherListView
                    objectName: "launcherListView"
                    anchors.fill: parent
                    anchors.margins: scaling.px(10, 2)
                    spacing: scaling.px(8, 2)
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
                        implicitHeight: cardRow.implicitHeight + scaling.px(16, 4)
                        radius: scaling.px(10, 3)
                        color: cardHover.hovered ? "#121E52" : "#070C24"
                        border.width: 1
                        border.color: appCard.pinned ? "#00E5FF" : (cardHover.hovered ? "#2979FF" : "#1F3370")

                        HoverHandler {
                            id: cardHover
                        }

                        RowLayout {
                            id: cardRow
                            anchors.fill: parent
                            anchors.margins: scaling.px(8, 2)
                            spacing: scaling.px(10, 2)

                            // App emblem
                            Rectangle {
                                width: scaling.px(36, 14)
                                height: scaling.px(36, 14)
                                radius: scaling.px(9, 3)
                                color: appCard.isCustom ? "#1B164F" : "#112457"
                                border.width: 1
                                border.color: appCard.pinned ? "#00E5FF" : (appCard.isCustom ? "#8055D9" : "#2979FF")

                                Text {
                                    anchors.centerIn: parent
                                    text: appCard.name.length > 0 ? appCard.name.charAt(0).toUpperCase() : "⚡"
                                    textFormat: Text.PlainText
                                    color: "#FFFFFF"
                                    font.pixelSize: scaling.sp(15, 7)
                                    font.bold: true
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: scaling.px(2, 2)

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: scaling.px(6, 2)

                                    Text {
                                        visible: appCard.pinned
                                        text: "★"
                                        color: "#00E5FF"
                                        font.pixelSize: scaling.sp(12, 7)
                                        font.bold: true
                                    }

                                    Text {
                                        objectName: "launcherName_" + appCard.index
                                        Layout.fillWidth: true
                                        text: appCard.name
                                        textFormat: Text.PlainText
                                        color: "#FFFFFF"
                                        font.pixelSize: scaling.sp(13, 7)
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }

                                    Rectangle {
                                        visible: appCard.isCustom
                                        radius: scaling.px(5, 3)
                                        color: "#1B164F"
                                        border.width: 1
                                        border.color: "#8055D9"
                                        implicitWidth: customBadgeLbl.implicitWidth + scaling.px(10, 4)
                                        implicitHeight: scaling.px(18, 4)
                                        Text {
                                            id: customBadgeLbl
                                            anchors.centerIn: parent
                                            text: "Özel"
                                            textFormat: Text.PlainText
                                            color: "#E0D4FF"
                                            font.pixelSize: scaling.sp(10, 7)
                                            font.bold: true
                                        }
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: appCard.description.length > 0 ? appCard.description : appCard.execCommand
                                    textFormat: Text.PlainText
                                    color: "#B8D8FF"
                                    font.pixelSize: scaling.sp(11, 7)
                                    elide: Text.ElideRight
                                }
                            }

                            // Action Buttons
                            RowLayout {
                                spacing: scaling.px(6, 2)

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "launchButton_" + appCard.index
                                    text: "Başlat"
                                    tone: "primary"
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(10, 2)
                                    rightPadding: scaling.px(10, 2)
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.launchItem(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "addFavButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "all"
                                    text: appCard.isFavorite ? "Favoride" : "Favori +"
                                    tone: appCard.isFavorite ? "primary" : "secondary"
                                    enabled: !appCard.isFavorite
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(9, 2)
                                    rightPadding: scaling.px(9, 2)
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.addFavoriteFromApp(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "pinFavButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                                    text: appCard.pinned ? "Çöz" : "Sabitle"
                                    tone: appCard.pinned ? "primary" : "secondary"
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(8, 2)
                                    rightPadding: scaling.px(8, 2)
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.togglePinned(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "moveUpButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                                    text: "↑"
                                    tone: "secondary"
                                    implicitWidth: scaling.px(30, 14)
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(4, 2)
                                    rightPadding: scaling.px(4, 2)
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.moveFavoriteUp(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "moveDownButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                                    text: "↓"
                                    tone: "secondary"
                                    implicitWidth: scaling.px(30, 14)
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(4, 2)
                                    rightPadding: scaling.px(4, 2)
                                    onClicked: {
                                        if (fullRoot.launcherModel) {
                                            fullRoot.launcherModel.moveFavoriteDown(appCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "removeFavButton_" + appCard.index
                                    visible: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                                    text: "Çıkar"
                                    tone: "danger"
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(8, 2)
                                    rightPadding: scaling.px(8, 2)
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
                    spacing: scaling.px(8, 2)

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                            ? "Henüz favori başlatıcı eklenmedi"
                            : "Aramanızla eşleşen uygulama bulunamadı"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: scaling.sp(14, 7)
                        font.bold: true
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: fullRoot.launcherModel && fullRoot.launcherModel.viewMode === "favorites"
                            ? "'Tüm Uygulamalar' sekmesinden favori ekleyin veya '+ Özel Başlatıcı' oluşturun."
                            : "Arama metnini temizleyin veya 'Yenile' butonuna tıklayın."
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: scaling.sp(12, 7)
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
                font.pixelSize: scaling.sp(11, 7)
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
        padding: scaling.px(18, 2)

        background: Rectangle {
            radius: scaling.px(14, 3)
            color: "#0A1030"
            border.width: 1
            border.color: "#2979FF"
        }

        header: Item {
            implicitHeight: scaling.px(42, 14)
            Text {
                anchors.left: parent.left
                anchors.leftMargin: scaling.px(18, 2)
                anchors.verticalCenter: parent.verticalCenter
                text: "Özel Başlatıcı Ekle"
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(15, 7)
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
            spacing: scaling.px(10, 2)

            Label {
                text: "Başlatıcı Adı *"
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(12, 7)
                font.bold: true
            }

            TextField {
                id: customNameInput
                objectName: "customNameInput"
                Layout.fillWidth: true
                placeholderText: "Örn: Terminal, Sistem Güncelleme"
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(13, 7)
                padding: scaling.px(8, 2)
                background: Rectangle {
                    radius: scaling.px(8, 3)
                    color: "#050818"
                    border.width: 1
                    border.color: customNameInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            Label {
                text: "Komut *"
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(12, 7)
                font.bold: true
            }

            TextField {
                id: customExecInput
                objectName: "customExecInput"
                Layout.fillWidth: true
                placeholderText: "Örn: konsole --workdir ~"
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(13, 7)
                padding: scaling.px(8, 2)
                background: Rectangle {
                    radius: scaling.px(8, 3)
                    color: "#050818"
                    border.width: 1
                    border.color: customExecInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            Label {
                text: "Açıklama (İsteğe Bağlı)"
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(12, 7)
                font.bold: true
            }

            TextField {
                id: customDescInput
                objectName: "customDescInput"
                Layout.fillWidth: true
                placeholderText: "Kısa açıklama..."
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(13, 7)
                padding: scaling.px(8, 2)
                background: Rectangle {
                    radius: scaling.px(8, 3)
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
                    font.pixelSize: scaling.sp(12, 7)
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Text {
                id: customErrorText
                visible: text.length > 0
                color: "#FF6B9D"
                font.pixelSize: scaling.sp(11, 7)
                font.bold: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: scaling.px(8, 2)
                Item { Layout.fillWidth: true }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "customCancelButton"
                    text: "Vazgeç"
                    tone: "secondary"
                    onClicked: customLauncherDialog.close()
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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
        padding: scaling.px(18, 2)

        background: Rectangle {
            radius: scaling.px(14, 3)
            color: "#0A1030"
            border.width: 1
            border.color: "#8055D9"
        }

        header: Item {
            implicitHeight: scaling.px(40, 14)
            Text {
                anchors.left: parent.left
                anchors.leftMargin: scaling.px(18, 2)
                anchors.verticalCenter: parent.verticalCenter
                text: "Favoriden Çıkar"
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(15, 7)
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
            spacing: scaling.px(14, 2)

            Text {
                objectName: "confirmRemoveFavMessage"
                Layout.fillWidth: true
                text: "\"" + fullRoot.pendingRemoveName + "\" favorilerden çıkarılacak. Devam etmek istiyor musunuz?"
                textFormat: Text.PlainText
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(13, 7)
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: scaling.px(8, 2)
                Item { Layout.fillWidth: true }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "confirmRemoveFavCancelButton"
                    text: "İptal"
                    tone: "secondary"
                    onClicked: confirmRemoveDialog.close()
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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
