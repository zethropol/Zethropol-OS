import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: fullRoot

    required property var accessModel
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
        widgetId: "quick-access"
        availableWidth: fullRoot.width
        availableHeight: fullRoot.height
        autoFit: fullRoot.autoFitScale
        userScaleMultiplier: fullRoot.scaleFactor
        textScale: fullRoot.textScale
    }

    property string pendingRemoveId: ""
    property string pendingRemoveName: ""
    property string selectedAddKind: "auto"

    implicitWidth: scaling.preferredWidth
    implicitHeight: scaling.preferredHeight
    Layout.minimumWidth: scaling.minWidth
    Layout.minimumHeight: scaling.minHeight
    Layout.preferredWidth: scaling.preferredWidth
    Layout.preferredHeight: scaling.preferredHeight

    function requestRemoveItem(itemId, itemName) {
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

            // Header Bar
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
                            text: "★"
                            color: Kirigami.Theme.highlightedTextColor
                            font.pixelSize: scaling.sp(16, 7)
                            font.bold: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            text: "Zethropol Hızlı Erişim"
                            textFormat: Text.PlainText
                            color: fullRoot.themeTextMain
                            font.pixelSize: scaling.sp(16, 7)
                            font.bold: true
                        }
                        Text {
                            objectName: "quickAccessStatsLabel"
                            text: "Toplam: " + (fullRoot.accessModel ? fullRoot.accessModel.totalCount : 0)
                                  + "  •  Sabitli: " + (fullRoot.accessModel ? fullRoot.accessModel.pinnedCount : 0)
                            textFormat: Text.PlainText
                            color: fullRoot.themeTextMuted
                            font.pixelSize: scaling.sp(11, 7)
                        }
                    }

                    ZethropolButton {
                        uiScale: scaling.effectiveScale
                        textScale: scaling.effectiveTextScale
                        objectName: "addAccessItemButton"
                        text: "+ Öğe Ekle"
                        tone: "primary"
                        onClicked: {
                            addNameInput.text = ""
                            addTargetInput.text = ""
                            fullRoot.selectedAddKind = "auto"
                            addPinCheck.checked = false
                            addErrorText.text = ""
                            addAccessDialog.open()
                            addNameInput.forceActiveFocus()
                        }
                    }
                }
            }

            // Filter Buttons & Search Box
            RowLayout {
                Layout.fillWidth: true
                spacing: scaling.px(6, 2)

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "filterAllAccessButton"
                    text: "Tümü"
                    checkable: true
                    checked: fullRoot.accessModel && fullRoot.accessModel.filterMode === "all"
                    onClicked: if (fullRoot.accessModel) fullRoot.accessModel.filterMode = "all"
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "filterFolderAccessButton"
                    text: "Klasörler"
                    checkable: true
                    checked: fullRoot.accessModel && fullRoot.accessModel.filterMode === "folder"
                    onClicked: if (fullRoot.accessModel) fullRoot.accessModel.filterMode = "folder"
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "filterFileAccessButton"
                    text: "Dosyalar"
                    checkable: true
                    checked: fullRoot.accessModel && fullRoot.accessModel.filterMode === "file"
                    onClicked: if (fullRoot.accessModel) fullRoot.accessModel.filterMode = "file"
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "filterLinkAccessButton"
                    text: "Bağlantılar"
                    checkable: true
                    checked: fullRoot.accessModel && fullRoot.accessModel.filterMode === "link"
                    onClicked: if (fullRoot.accessModel) fullRoot.accessModel.filterMode = "link"
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "filterPinnedAccessButton"
                    text: "Sabitlenenler"
                    checkable: true
                    checked: fullRoot.accessModel && fullRoot.accessModel.filterMode === "pinned"
                    onClicked: if (fullRoot.accessModel) fullRoot.accessModel.filterMode = "pinned"
                }

                Item { Layout.fillWidth: true }

                TextField {
                    id: searchAccessInput
                    objectName: "searchAccessInput"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 60
                    Layout.maximumWidth: scaling.px(200, 80)
                    placeholderText: "Yol veya ad ara..."
                    placeholderTextColor: fullRoot.themeTextMuted
                    color: fullRoot.themeTextMain
                    font.pixelSize: scaling.sp(12, 7)
                    padding: scaling.px(7, 2)
                    text: fullRoot.accessModel ? fullRoot.accessModel.searchQuery : ""
                    onTextChanged: if (fullRoot.accessModel) fullRoot.accessModel.searchQuery = text
                    background: Rectangle {
                        radius: scaling.px(8, 3)
                        color: fullRoot.themeBgBase
                        border.width: 1
                        border.color: searchAccessInput.activeFocus ? fullRoot.themeAccent : Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)
                    }
                }
            }

            // Error Banner
            Rectangle {
                visible: fullRoot.accessModel && fullRoot.accessModel.lastError.length > 0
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
                    text: fullRoot.accessModel ? fullRoot.accessModel.lastError : ""
                    textFormat: Text.PlainText
                    color: "#FFFFFF"
                    font.pixelSize: scaling.sp(11, 7)
                    wrapMode: Text.WordWrap
                }
            }

            // Items List Surface
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: scaling.px(12, 3)
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"
                clip: true

                ListView {
                    id: accessListView
                    objectName: "accessListView"
                    anchors.fill: parent
                    anchors.margins: scaling.px(10, 2)
                    spacing: scaling.px(8, 2)
                    clip: true
                    model: fullRoot.accessModel

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }

                    delegate: Rectangle {
                        id: accessCard
                        required property int index
                        required property string itemId
                        required property string name
                        required property string target
                        required property string kind
                        required property string kindLabel
                        required property bool pinned
                        required property bool targetExists

                        width: accessListView.width
                        implicitHeight: rowLay.implicitHeight + scaling.px(16, 4)
                        radius: scaling.px(10, 3)
                        color: cardHover.hovered ? "#121E52" : "#070C24"
                        border.width: 1
                        border.color: accessCard.pinned ? "#00E5FF" : (cardHover.hovered ? "#2979FF" : "#1F3370")
                        opacity: accessCard.targetExists ? 1.0 : 0.78

                        HoverHandler {
                            id: cardHover
                        }

                        RowLayout {
                            id: rowLay
                            anchors.fill: parent
                            anchors.margins: scaling.px(8, 2)
                            spacing: scaling.px(10, 2)

                            // Kind emblem
                            Rectangle {
                                width: scaling.px(36, 14)
                                height: scaling.px(36, 14)
                                radius: scaling.px(9, 3)
                                color: accessCard.kind === "link"
                                    ? "#1B164F"
                                    : (accessCard.kind === "file" ? "#0B2942" : "#112457")
                                border.width: 1
                                border.color: accessCard.kind === "link"
                                    ? "#8055D9"
                                    : (accessCard.kind === "file" ? "#00E5FF" : "#2979FF")

                                Text {
                                    anchors.centerIn: parent
                                    text: accessCard.kind === "link"
                                        ? "↗"
                                        : (accessCard.kind === "file" ? "▤" : "▣")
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
                                        visible: accessCard.pinned
                                        text: "★"
                                        color: "#00E5FF"
                                        font.pixelSize: scaling.sp(12, 7)
                                        font.bold: true
                                    }

                                    Text {
                                        objectName: "accessName_" + accessCard.index
                                        Layout.fillWidth: true
                                        text: accessCard.name
                                        textFormat: Text.PlainText
                                        color: "#FFFFFF"
                                        font.pixelSize: scaling.sp(13, 7)
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }

                                    Rectangle {
                                        radius: scaling.px(5, 3)
                                        color: "#112457"
                                        border.width: 1
                                        border.color: "#2979FF"
                                        implicitWidth: kindBadgeTxt.implicitWidth + scaling.px(10, 4)
                                        implicitHeight: scaling.px(18, 4)
                                        Text {
                                            id: kindBadgeTxt
                                            anchors.centerIn: parent
                                            text: accessCard.kindLabel
                                            textFormat: Text.PlainText
                                            color: "#EAF2FF"
                                            font.pixelSize: scaling.sp(10, 7)
                                            font.bold: true
                                        }
                                    }

                                    Rectangle {
                                        visible: !accessCard.targetExists
                                        radius: scaling.px(5, 3)
                                        color: "#361233"
                                        border.width: 1
                                        border.color: "#FF4D8D"
                                        implicitWidth: missingTxt.implicitWidth + scaling.px(10, 4)
                                        implicitHeight: scaling.px(18, 4)
                                        Text {
                                            id: missingTxt
                                            anchors.centerIn: parent
                                            text: "Yol yok"
                                            textFormat: Text.PlainText
                                            color: "#FFFFFF"
                                            font.pixelSize: scaling.sp(10, 7)
                                            font.bold: true
                                        }
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: accessCard.target
                                    textFormat: Text.PlainText
                                    color: "#B8D8FF"
                                    font.pixelSize: scaling.sp(11, 7)
                                    elide: Text.ElideMiddle
                                }
                            }

                            RowLayout {
                                spacing: scaling.px(6, 2)

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "openAccessButton_" + accessCard.index
                                    text: "Aç"
                                    tone: "primary"
                                    enabled: accessCard.targetExists
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(10, 2)
                                    rightPadding: scaling.px(10, 2)
                                    onClicked: {
                                        if (fullRoot.accessModel) {
                                            fullRoot.accessModel.openItem(accessCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "pinAccessButton_" + accessCard.index
                                    text: accessCard.pinned ? "Çöz" : "Sabitle"
                                    tone: accessCard.pinned ? "primary" : "secondary"
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(8, 2)
                                    rightPadding: scaling.px(8, 2)
                                    onClicked: {
                                        if (fullRoot.accessModel) {
                                            fullRoot.accessModel.togglePinned(accessCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "moveUpAccessButton_" + accessCard.index
                                    text: "↑"
                                    tone: "secondary"
                                    implicitWidth: scaling.px(30, 14)
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(4, 2)
                                    rightPadding: scaling.px(4, 2)
                                    onClicked: {
                                        if (fullRoot.accessModel) {
                                            fullRoot.accessModel.moveItemUp(accessCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "moveDownAccessButton_" + accessCard.index
                                    text: "↓"
                                    tone: "secondary"
                                    implicitWidth: scaling.px(30, 14)
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(4, 2)
                                    rightPadding: scaling.px(4, 2)
                                    onClicked: {
                                        if (fullRoot.accessModel) {
                                            fullRoot.accessModel.moveItemDown(accessCard.itemId)
                                        }
                                    }
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "removeAccessButton_" + accessCard.index
                                    text: "Çıkar"
                                    tone: "danger"
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(8, 2)
                                    rightPadding: scaling.px(8, 2)
                                    onClicked: fullRoot.requestRemoveItem(accessCard.itemId, accessCard.name)
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    objectName: "emptyQuickAccessBox"
                    anchors.centerIn: parent
                    visible: !fullRoot.accessModel || fullRoot.accessModel.filteredCount === 0
                    spacing: scaling.px(8, 2)

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Bu filtre veya arama ile eşleşen öğe yok"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: scaling.sp(14, 7)
                        font.bold: true
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "'+ Öğe Ekle' butonunu kullanarak klasör, dosya veya bağlantı ekleyin."
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: scaling.sp(12, 7)
                    }
                }
            }

            // Footer status
            Text {
                objectName: "lastOpenedStatusLabel"
                visible: fullRoot.accessModel && fullRoot.accessModel.lastOpenedName.length > 0
                Layout.fillWidth: true
                text: "Son açılan: " + (fullRoot.accessModel ? fullRoot.accessModel.lastOpenedName : "")
                textFormat: Text.PlainText
                color: "#00E5FF"
                font.pixelSize: scaling.sp(11, 7)
                elide: Text.ElideRight
            }
        }
    }

    // Add Custom Item Dialog
    Dialog {
        id: addAccessDialog
        objectName: "addAccessItemDialog"
        modal: true
        anchors.centerIn: parent
        width: Math.min(440, fullRoot.width - 36)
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
                text: "Hızlı Erişim Öğesi Ekle"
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
                text: "Öğe Adı *"
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(12, 7)
                font.bold: true
            }

            TextField {
                id: addNameInput
                objectName: "addAccessNameInput"
                Layout.fillWidth: true
                placeholderText: "Örn: Proje Klasörü, Belgelerim, Zethropol Portal"
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(13, 7)
                padding: scaling.px(8, 2)
                background: Rectangle {
                    radius: scaling.px(8, 3)
                    color: "#050818"
                    border.width: 1
                    border.color: addNameInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            Label {
                text: "Hedef Yol veya URL *"
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(12, 7)
                font.bold: true
            }

            TextField {
                id: addTargetInput
                objectName: "addAccessTargetInput"
                Layout.fillWidth: true
                placeholderText: "Örn: ~/Belgeler/Rapor.pdf veya https://example.org"
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(13, 7)
                padding: scaling.px(8, 2)
                background: Rectangle {
                    radius: scaling.px(8, 3)
                    color: "#050818"
                    border.width: 1
                    border.color: addTargetInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            Label {
                text: "Tür"
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(12, 7)
                font.bold: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: scaling.px(6, 2)

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "addKindAutoButton"
                    Layout.fillWidth: true
                    text: "Otomatik"
                    checkable: true
                    checked: fullRoot.selectedAddKind === "auto"
                    onClicked: fullRoot.selectedAddKind = "auto"
                }
                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "addKindFolderButton"
                    Layout.fillWidth: true
                    text: "Klasör"
                    checkable: true
                    checked: fullRoot.selectedAddKind === "folder"
                    onClicked: fullRoot.selectedAddKind = "folder"
                }
                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "addKindFileButton"
                    Layout.fillWidth: true
                    text: "Dosya"
                    checkable: true
                    checked: fullRoot.selectedAddKind === "file"
                    onClicked: fullRoot.selectedAddKind = "file"
                }
                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "addKindLinkButton"
                    Layout.fillWidth: true
                    text: "Bağlantı"
                    checkable: true
                    checked: fullRoot.selectedAddKind === "link"
                    onClicked: fullRoot.selectedAddKind = "link"
                }
            }

            CheckBox {
                id: addPinCheck
                objectName: "addAccessPinCheck"
                text: "Üstte sabitlenmiş olarak ekle"
                contentItem: Text {
                    leftPadding: addPinCheck.indicator.width + addPinCheck.spacing
                    text: addPinCheck.text
                    color: "#FFFFFF"
                    font.pixelSize: scaling.sp(12, 7)
                    verticalAlignment: Text.AlignVCenter
                }
            }

            Text {
                id: addErrorText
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
                    objectName: "addAccessCancelButton"
                    text: "Vazgeç"
                    tone: "secondary"
                    onClicked: addAccessDialog.close()
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "addAccessSaveButton"
                    text: "Ekle"
                    tone: "primary"
                    onClicked: {
                        const n = addNameInput.text.trim()
                        const tgt = addTargetInput.text.trim()
                        if (n.length === 0 || tgt.length === 0) {
                            addErrorText.text = "Lütfen ad ve hedef yol/URL alanlarını doldurun."
                            return
                        }
                        if (fullRoot.accessModel) {
                            const created = fullRoot.accessModel.addCustomItem(
                                n, tgt, fullRoot.selectedAddKind, addPinCheck.checked)
                            if (created.length > 0) {
                                addAccessDialog.close()
                            } else {
                                addErrorText.text = fullRoot.accessModel.lastError
                            }
                        }
                    }
                }
            }
        }
    }

    // Confirm Remove Dialog
    Dialog {
        id: confirmRemoveDialog
        objectName: "confirmRemoveAccessDialog"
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
                text: "Öğeyi Çıkar"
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
                objectName: "confirmRemoveAccessMessage"
                Layout.fillWidth: true
                text: "\"" + fullRoot.pendingRemoveName + "\" hızlı erişim listesinden çıkarılacak. Devam etmek istiyor musunuz?"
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
                    objectName: "confirmRemoveAccessCancelButton"
                    text: "İptal"
                    tone: "secondary"
                    onClicked: confirmRemoveDialog.close()
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "confirmRemoveAccessAcceptButton"
                    text: "Çıkar"
                    tone: "danger"
                    onClicked: {
                        const target = fullRoot.pendingRemoveId
                        confirmRemoveDialog.close()
                        if (fullRoot.accessModel && target.length > 0) {
                            fullRoot.accessModel.removeItem(target)
                        }
                    }
                }
            }
        }
    }
}
