import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
    id: compatibilityPage
    objectName: "compatibilityPage"

    property string pendingRemoveProfile: ""
    property string pendingGamingProfile: ""
    property string pendingRuntimeProfile: ""
    property string pendingRuntimeComponentId: ""
    property string pendingRuntimeComponentTitle: ""
    property string pendingUninstallProfile: ""
    property string pendingUninstallAppId: ""
    property string pendingUninstallAppName: ""
    property string pendingUninstallPreview: ""
    property string pendingTweakKind: ""
    property string pendingTweakSummary: ""
    property string pendingTweakArg1: ""
    property string pendingTweakArg2: ""
    property string pendingProtonActionKind: ""
    property string pendingProtonTarget: ""
    property bool gamingNoticeAccepted: false
    property bool gamingIncludeVkd3d: false
    property string selectedTargetPath: ""
    property string selectedRunProfile: "default-win64"
    property string selectedRenderer: "auto"
    property bool sandboxEnabled: true

    function profileModelList() {
        var names = []
        var list = CompatibilityBridge.profiles || []
        for (var i = 0; i < list.length; ++i) {
            if (list[i] && list[i].profile)
                names.push(String(list[i].profile))
        }
        if (names.indexOf("default-win64") < 0)
            names.push("default-win64")
        if (names.indexOf("classic-win32") < 0)
            names.push("classic-win32")
        return names
    }

    FileDialog {
        id: targetFileDialog
        title: "Windows Uygulaması veya Kurulum Dosyası Seç"
        nameFilters: ["Windows Uygulamaları (*.exe *.msi *.lnk)", "Tüm Dosyalar (*)"]
        onAccepted: {
            selectedTargetPath = CompatibilityBridge.localPathFromUrl(selectedFile)
        }
    }

    Dialog {
        id: initProfileDialog
        objectName: "initProfileDialog"
        parent: Overlay.overlay
        z: 1000
        title: "Yeni İzole Wine Profili Oluştur"
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        width: Math.min(parent ? parent.width - 40 : 460, 460)
        anchors.centerIn: Overlay.overlay
        property bool actionInFlight: false

        function confirmInitProfile() {
            if (actionInFlight || CompatibilityBridge.busy)
                return
            actionInFlight = true
            CompatibilityBridge.initProfile(
                newProfileNameField.text.trim(),
                newTemplateBox.currentText,
                newRendererBox.currentText,
                newSandboxCheck.checked,
                false
            )
            close()
        }

        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: initProfileDialog.opened
            onActivated: initProfileDialog.confirmInitProfile()
        }

        onOpened: {
            actionInFlight = false
            newProfileNameField.text = "default-win64"
            newTemplateBox.currentIndex = 0
            newRendererBox.currentIndex = 0
            newSandboxCheck.checked = true
        }

        footer: DialogButtonBox {
            ZethropolButton {
                objectName: "initProfileCancelBtn"
                text: "İptal"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: initProfileDialog.close()
            }
            ZethropolButton {
                objectName: "initProfileOkBtn"
                text: "Oluştur"
                highlighted: true
                enabled: !CompatibilityBridge.busy && !initProfileDialog.actionInFlight
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: initProfileDialog.confirmInitProfile()
            }
        }

        contentItem: ColumnLayout {
            spacing: 10

            Label {
                text: "Profil Adı (küçük harf, rakam, '-' ve '_'):"
                textFormat: Text.PlainText
            }

            TextField {
                id: newProfileNameField
                Layout.fillWidth: true
                placeholderText: "ör. default-win64, classic-win32, ofis"
            }

            Label {
                text: "Profil Şablonu:"
                textFormat: Text.PlainText
            }

            ComboBox {
                id: newTemplateBox
                Layout.fillWidth: true
                model: ["default-win64", "classic-win32"]
                onCurrentTextChanged: {
                    if (newProfileNameField.text === "default-win64" || newProfileNameField.text === "classic-win32" || newProfileNameField.text === "")
                        newProfileNameField.text = currentText
                    if (currentText === "classic-win32")
                        newRendererBox.currentIndex = 2
                    else
                        newRendererBox.currentIndex = 0
                }
            }

            Label {
                text: "Varsayılan Grafik Motoru:"
                textFormat: Text.PlainText
            }

            ComboBox {
                id: newRendererBox
                Layout.fillWidth: true
                model: ["auto", "dxvk", "wined3d"]
            }

            CheckBox {
                id: newSandboxCheck
                checked: true
                text: "bubblewrap (bwrap) yazma izolasyonu varsayılan aktif"
            }

            Label {
                text: "Oluşturulan profilde Z:\\ kök bağı kaldırılır, tr_TR.UTF-8 yerel ayarı ve Türkçe yazı tipi eşlemesi otomatik uygulanır."
                textFormat: Text.PlainText
                opacity: 0.7
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }
    }

    Dialog {
        id: installWizardConfirmDialog
        objectName: "installWizardConfirmDialog"
        parent: Overlay.overlay
        z: 1000
        title: "Windows Uygulaması Kurulum Onayı"
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        anchors.centerIn: Overlay.overlay
        width: Math.min(parent ? parent.width - 40 : 540, 540)
        property bool actionInFlight: false

        onOpened: actionInFlight = false

        function confirmInstallWizard() {
            if (actionInFlight || CompatibilityBridge.busy)
                return
            if (selectedTargetPath.trim() === "" || selectedRunProfile === "")
                return
            actionInFlight = true
            CompatibilityBridge.runInstallWizard(selectedTargetPath, selectedRunProfile, true)
            close()
        }

        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: installWizardConfirmDialog.opened
            onActivated: installWizardConfirmDialog.confirmInstallWizard()
        }

        footer: DialogButtonBox {
            ZethropolButton {
                objectName: "installWizardCancelBtn"
                text: "İptal"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: installWizardConfirmDialog.close()
            }
            ZethropolButton {
                objectName: "installWizardOkBtn"
                text: "Kurulumu Başlat"
                highlighted: true
                enabled: !CompatibilityBridge.busy && !installWizardConfirmDialog.actionInFlight
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: installWizardConfirmDialog.confirmInstallWizard()
            }
        }

        ColumnLayout {
            width: parent.width
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: "Kurulum Dosyası: " + selectedTargetPath
                      + "\nHedef Prefix: " + selectedRunProfile
                textFormat: Text.PlainText
                font.bold: true
                wrapMode: Text.WordWrap
            }

            Label {
                Layout.fillWidth: true
                text: "Kurulum seçilen Wine prefix'i içinde bwrap izolasyonuyla çalıştırılır. Başarısız olursa prefix otomatik silinmez veya sıfırlanmaz; kurulum sonrası uygulama envanteri yeniden taranır."
                textFormat: Text.PlainText
                font.pixelSize: 12
                opacity: 0.85
                wrapMode: Text.WordWrap
            }
        }
    }

    Dialog {
        id: tweaksConfirmDialog
        objectName: "tweaksConfirmDialog"
        parent: Overlay.overlay
        z: 1000
        title: "Prefix İnce Ayar Onayı"
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        anchors.centerIn: Overlay.overlay
        width: Math.min(parent ? parent.width - 40 : 500, 500)
        property bool actionInFlight: false

        onOpened: actionInFlight = false

        function confirmAction() {
            if (actionInFlight || CompatibilityBridge.busy)
                return
            actionInFlight = true
            var p = CompatibilityBridge.tweaksActiveProfile !== "" ? CompatibilityBridge.tweaksActiveProfile : selectedRunProfile
            if (pendingTweakKind === "winver") {
                CompatibilityBridge.setPrefixWindowsVersion(p, pendingTweakArg1)
            } else if (pendingTweakKind === "dpi") {
                CompatibilityBridge.setPrefixDpi(p, parseInt(pendingTweakArg1, 10))
            } else if (pendingTweakKind === "dll_set") {
                CompatibilityBridge.setPrefixDllOverride(p, pendingTweakArg1, pendingTweakArg2)
            } else if (pendingTweakKind === "dll_remove") {
                CompatibilityBridge.removePrefixDllOverride(p, pendingTweakArg1)
            }
            close()
        }

        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: tweaksConfirmDialog.opened
            onActivated: tweaksConfirmDialog.confirmAction()
        }

        footer: DialogButtonBox {
            ZethropolButton {
                objectName: "tweaksConfirmCancelBtn"
                text: "İptal"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: tweaksConfirmDialog.close()
            }
            ZethropolButton {
                objectName: "tweaksConfirmOkBtn"
                text: "Onayla"
                highlighted: true
                enabled: !CompatibilityBridge.busy
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: tweaksConfirmDialog.confirmAction()
            }
        }

        ColumnLayout {
            width: parent.width
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: pendingTweakSummary
                textFormat: Text.PlainText
                font.bold: true
                wrapMode: Text.WordWrap
            }

            Label {
                Layout.fillWidth: true
                text: "Değişiklik öncesinde prefix'in user.reg dosyası yedeklenir; diğer tüm registry değerleri korunur."
                textFormat: Text.PlainText
                font.pixelSize: 12
                opacity: 0.85
                wrapMode: Text.WordWrap
            }
        }
    }

    Dialog {
        id: uninstallAppDialog
        objectName: "uninstallAppDialog"
        parent: Overlay.overlay
        z: 1000
        title: "Windows Uygulaması Kaldırma Onayı"
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        anchors.centerIn: Overlay.overlay
        width: Math.min(parent ? parent.width - 40 : 520, 520)
        property bool actionInFlight: false

        onOpened: actionInFlight = false

        function confirmUninstall() {
            if (actionInFlight || CompatibilityBridge.busy)
                return
            actionInFlight = true
            if (pendingUninstallProfile !== "" && pendingUninstallAppId !== "") {
                CompatibilityBridge.uninstallInstalledApp(pendingUninstallProfile, pendingUninstallAppId, true)
            }
            close()
        }

        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: uninstallAppDialog.opened
            onActivated: uninstallAppDialog.confirmUninstall()
        }

        footer: DialogButtonBox {
            ZethropolButton {
                objectName: "uninstallAppCancelBtn"
                text: "İptal"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: uninstallAppDialog.close()
            }
            ZethropolButton {
                objectName: "uninstallAppOkBtn"
                text: "Kaldırmayı Onayla"
                highlighted: true
                enabled: !CompatibilityBridge.busy
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: uninstallAppDialog.confirmUninstall()
            }
        }

        ColumnLayout {
            width: parent.width
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: "Uygulama: " + pendingUninstallAppName
                      + "\nPrefix: " + pendingUninstallProfile
                      + "\nKaldırma komutu: " + pendingUninstallPreview
                textFormat: Text.PlainText
                font.bold: true
                wrapMode: Text.WordWrap
            }

            Label {
                Layout.fillWidth: true
                text: "Bu işlem yalnızca doğrulanmış Windows kaldırıcısını seçili prefix içinde çalıştırır; zorla dosya silme veya registry temizliği yapmaz. İşlem sonunda envanter yeniden taranır."
                textFormat: Text.PlainText
                font.pixelSize: 12
                opacity: 0.85
                wrapMode: Text.WordWrap
            }
        }
    }

    Dialog {
        id: runtimeInstallDialog
        objectName: "runtimeInstallDialog"
        parent: Overlay.overlay
        z: 1000
        title: "Runtime / Bağımlılık Kurulum Onayı"
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        anchors.centerIn: Overlay.overlay
        width: Math.min(parent ? parent.width - 40 : 520, 520)
        property bool actionInFlight: false

        onOpened: actionInFlight = false

        function confirmRuntimeInstall() {
            if (actionInFlight || CompatibilityBridge.busy)
                return
            actionInFlight = true
            if (pendingRuntimeProfile !== "" && pendingRuntimeComponentId !== "") {
                CompatibilityBridge.installRuntime(pendingRuntimeProfile, pendingRuntimeComponentId)
            }
            close()
        }

        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: runtimeInstallDialog.opened
            onActivated: runtimeInstallDialog.confirmRuntimeInstall()
        }

        footer: DialogButtonBox {
            ZethropolButton {
                objectName: "runtimeInstallCancelBtn"
                text: "İptal"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: runtimeInstallDialog.close()
            }
            ZethropolButton {
                objectName: "runtimeInstallOkBtn"
                text: "Kurulumu Onayla"
                highlighted: true
                enabled: !CompatibilityBridge.busy
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: runtimeInstallDialog.confirmRuntimeInstall()
            }
        }

        ColumnLayout {
            width: parent.width
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: "Hedef Prefix: " + pendingRuntimeProfile
                      + "\nBileşen: " + pendingRuntimeComponentTitle + " (" + pendingRuntimeComponentId + ")"
                textFormat: Text.PlainText
                font.bold: true
                wrapMode: Text.WordWrap
            }

            Label {
                Layout.fillWidth: true
                text: "Bu işlem Winetricks kullanarak yalnızca seçili Wine prefix'i üzerinde çalışır; sistem geneline veya diğer prefix'lere müdahale etmez. Kurulum başarısız olursa otomatik geri alma yapılmaz, prefix bütünlüğü denetlenir."
                textFormat: Text.PlainText
                font.pixelSize: 12
                opacity: 0.85
                wrapMode: Text.WordWrap
            }
        }
    }

    Dialog {
        id: removeProfileDialog
        objectName: "removeProfileDialog"
        parent: Overlay.overlay
        z: 1000
        title: "Profil Silme Onayı"
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        width: Math.min(parent ? parent.width - 40 : 440, 440)
        anchors.centerIn: Overlay.overlay
        property bool actionInFlight: false

        onOpened: actionInFlight = false

        function confirmRemoveProfile() {
            if (actionInFlight || CompatibilityBridge.busy)
                return
            actionInFlight = true
            if (pendingRemoveProfile !== "") {
                CompatibilityBridge.removeProfile(pendingRemoveProfile, true)
                pendingRemoveProfile = ""
            }
            close()
        }

        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: removeProfileDialog.opened
            onActivated: removeProfileDialog.confirmRemoveProfile()
        }

        footer: DialogButtonBox {
            ZethropolButton {
                objectName: "removeProfileCancelBtn"
                text: "İptal"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: removeProfileDialog.close()
            }
            ZethropolButton {
                objectName: "removeProfileOkBtn"
                text: "Silmeyi Onayla"
                tone: "danger"
                enabled: !CompatibilityBridge.busy && !removeProfileDialog.actionInFlight
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: removeProfileDialog.confirmRemoveProfile()
            }
        }

        contentItem: ColumnLayout {
            spacing: 10

            Label {
                text: "'" + pendingRemoveProfile + "' profilini kalıcı olarak silmek istediğinizden emin misiniz?"
                textFormat: Text.PlainText
                font.bold: true
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Label {
                text: "Bu işlem yalnızca bu profile ait yalıtılmış prefix dizinini ve Zethropol tarafından oluşturulmuş .desktop kısayollarını kaldırır. Diğer kullanıcı dosyalarınıza dokunulmaz."
                textFormat: Text.PlainText
                opacity: 0.7
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }
    }

    Dialog {
        id: gamingLayersDialog
        objectName: "gamingLayersDialog"
        parent: Overlay.overlay
        z: 1000
        title: "İzole Prefix DXVK / VKD3D Yönetimi"
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        width: Math.min(parent ? parent.width - 40 : 500, 500)
        anchors.centerIn: Overlay.overlay
        property bool actionInFlight: false

        onOpened: {
            actionInFlight = false
            gamingNoticeAccepted = false
            gamingIncludeVkd3d = false
        }

        function confirmInstallGamingLayers() {
            if (actionInFlight || !gamingNoticeAccepted || CompatibilityBridge.busy || pendingGamingProfile === "")
                return
            actionInFlight = true
            CompatibilityBridge.installGamingLayers(
                pendingGamingProfile,
                gamingIncludeVkd3d,
                gamingNoticeAccepted
            )
            close()
        }

        function confirmRemoveGamingLayers() {
            if (actionInFlight || CompatibilityBridge.busy || pendingGamingProfile === "")
                return
            actionInFlight = true
            CompatibilityBridge.removeGamingLayers(pendingGamingProfile)
            close()
        }

        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: gamingLayersDialog.opened && gamingNoticeAccepted
            onActivated: gamingLayersDialog.confirmInstallGamingLayers()
        }

        footer: DialogButtonBox {
            ZethropolButton {
                objectName: "gamingLayersCloseBtn"
                text: "Kapat"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: gamingLayersDialog.close()
            }
        }

        contentItem: ColumnLayout {
            spacing: 10

            Label {
                text: "Hedef Profil: " + pendingGamingProfile
                textFormat: Text.PlainText
                font.bold: true
            }

            Label {
                text: "Donanım Sınıfı: " + CompatibilityBridge.gpuTierLabel
                textFormat: Text.PlainText
                font.pixelSize: 12
                opacity: 0.8
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: anticheatDialogLabel.implicitHeight + 16
                radius: 6
                color: palette.window
                border.width: 1
                border.color: "#fb7185"

                Label {
                    id: anticheatDialogLabel
                    anchors.fill: parent
                    anchors.margins: 8
                    text: CompatibilityBridge.anticheatNotice
                    textFormat: Text.PlainText
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                }
            }

            CheckBox {
                id: includeVkd3dCheck
                checked: gamingIncludeVkd3d
                text: "VKD3D-Proton (D3D12) katmanını da dahil et (isteğe bağlı)"
                onCheckedChanged: gamingIncludeVkd3d = checked
            }

            CheckBox {
                id: acceptAnticheatNoticeCheck
                objectName: "gamingLayersAcceptCheck"
                checked: gamingNoticeAccepted
                text: "Anti-cheat atlatma yapmayacağımı ve oyun EULA / kullanım koşullarını kabul ettiğimi onaylıyorum."
                onCheckedChanged: gamingNoticeAccepted = checked
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ZethropolButton {
                    objectName: "gamingLayersInstallBtn"
                    text: "İzole Prefix'e Kur"
                    highlighted: true
                    enabled: gamingNoticeAccepted && !CompatibilityBridge.busy && !gamingLayersDialog.actionInFlight && pendingGamingProfile !== ""
                    onClicked: gamingLayersDialog.confirmInstallGamingLayers()
                }

                ZethropolButton {
                    objectName: "gamingLayersRemoveBtn"
                    text: "DXVK/VKD3D Kaldır"
                    enabled: !CompatibilityBridge.busy && !gamingLayersDialog.actionInFlight && pendingGamingProfile !== ""
                    onClicked: gamingLayersDialog.confirmRemoveGamingLayers()
                }
            }
        }
    }

    Dialog {
        id: protonActionConfirmDialog
        objectName: "protonActionConfirmDialog"
        parent: Overlay.overlay
        z: 1000
        title: pendingProtonActionKind === "remove" ? "GE-Proton Kaldırma Onayı" : "GE-Proton İndirme ve Kurulum Onayı"
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        anchors.centerIn: Overlay.overlay
        width: Math.min(parent ? parent.width - 40 : 520, 520)
        property bool actionInFlight: false

        onOpened: actionInFlight = false

        function confirmProtonAction() {
            if (actionInFlight || CompatibilityBridge.busy || pendingProtonTarget === "")
                return
            actionInFlight = true
            if (pendingProtonActionKind === "remove") {
                CompatibilityBridge.removeGeProton(pendingProtonTarget, true)
            } else {
                CompatibilityBridge.installGeProton(pendingProtonTarget, true)
            }
            close()
        }

        Shortcut {
            sequences: ["Return", "Enter"]
            enabled: protonActionConfirmDialog.opened
            onActivated: protonActionConfirmDialog.confirmProtonAction()
        }

        footer: DialogButtonBox {
            ZethropolButton {
                objectName: "protonActionCancelBtn"
                text: "İptal"
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: protonActionConfirmDialog.close()
            }
            ZethropolButton {
                objectName: "protonActionOkBtn"
                text: pendingProtonActionKind === "remove" ? "Kaldırmayı Onayla" : "İndir ve Kur"
                highlighted: pendingProtonActionKind !== "remove"
                tone: pendingProtonActionKind === "remove" ? "danger" : "primary"
                enabled: !CompatibilityBridge.busy && !protonActionConfirmDialog.actionInFlight
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                onClicked: protonActionConfirmDialog.confirmProtonAction()
            }
        }

        ColumnLayout {
            width: parent.width
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: (pendingProtonActionKind === "remove" ? "Kaldırılacak GE-Proton: " : "İndirilecek GE-Proton: ") + pendingProtonTarget
                textFormat: Text.PlainText
                font.bold: true
                wrapMode: Text.WordWrap
            }

            Label {
                Layout.fillWidth: true
                text: pendingProtonActionKind === "remove"
                      ? "Kaldırma öncesinde CompatToolMapping eşleştirmeleri kontrol edilir; kullanımdaki sürüm silinmez."
                      : "Arşiv resmi GitHub Releases üzerinden HTTPS ile indirilir, checksum doğrulanır ve compatibilitytools.d içine güvenli biçimde çıkarılır."
                textFormat: Text.PlainText
                font.pixelSize: 12
                opacity: 0.85
                wrapMode: Text.WordWrap
            }
        }
    }

    Flickable {
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: mainColumn.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: mainColumn
            width: parent.width
            spacing: 14

            // Header
            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Label {
                        text: "Windows Uyumluluğu"
                        font.pixelSize: 32
                    }

                    Label {
                        text: "Yalıtılmış Wine profilleri, Türkçe yerel ayar/yazı tipi ve güvenli .exe/.msi çalıştırıcı"
                        opacity: 0.7
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                BusyIndicator {
                    running: CompatibilityBridge.busy || CompatibilityBridge.launching
                    visible: running
                    implicitWidth: 28
                    implicitHeight: 28
                }

                ZethropolButton {
                    text: "Yenile"
                    enabled: !CompatibilityBridge.busy
                    onClicked: CompatibilityBridge.refresh()
                }

                ZethropolButton {
                    text: "+ Yeni Profil"
                    enabled: CompatibilityBridge.available && !CompatibilityBridge.busy
                    onClicked: initProfileDialog.open()
                }
            }

            // Status / error bar
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: statusLabel.implicitHeight + 18
                radius: 6
                color: palette.alternateBase
                border.width: 1
                border.color: CompatibilityBridge.lastError !== "" ? "#fb7185" : palette.mid

                Label {
                    id: statusLabel
                    anchors.fill: parent
                    anchors.margins: 9
                    text: CompatibilityBridge.statusMessage
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                }
            }

            // Graceful unavailable notice
            Rectangle {
                visible: !CompatibilityBridge.available
                Layout.fillWidth: true
                implicitHeight: unavailableCol.implicitHeight + 24
                radius: 8
                color: palette.alternateBase
                border.width: 1
                border.color: palette.mid

                ColumnLayout {
                    id: unavailableCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6

                    Label {
                        text: "zethropol-compatibility kurulu değil"
                        font.pixelSize: 18
                        font.bold: true
                    }

                    Label {
                        text: "Windows uyumluluk araçları (zethropol-prefix-ctl ve zethropol-wine-run) bu sistemde bulunamadı. Paketi kurduktan sonra Yenile düğmesiyle etkinleştirebilirsiniz."
                        textFormat: Text.PlainText
                        opacity: 0.75
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }

            // Hardware / Runtime Summary Cards
            GridLayout {
                visible: CompatibilityBridge.available
                columns: 2
                Layout.fillWidth: true
                rowSpacing: 10
                columnSpacing: 10

                Rectangle {
                    color: palette.alternateBase
                    Layout.fillWidth: true
                    implicitHeight: 96
                    radius: 8
                    border.width: 1
                    border.color: palette.mid

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 4
                        Label { text: "Wine Çalışma Zamanı"; font.pixelSize: 16; font.bold: true }
                        Label {
                            text: CompatibilityBridge.wineVersion + " (" + CompatibilityBridge.wineMode + ")"
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: CompatibilityBridge.wineMode === "wow64-only"
                                  ? "Saf WoW64: classic-win32 otomatik win64-wow64 kipinde çalışır"
                                  : "Çoklu mimari desteği algılandı"
                            textFormat: Text.PlainText
                            opacity: 0.65
                            font.pixelSize: 12
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle {
                    color: palette.alternateBase
                    Layout.fillWidth: true
                    implicitHeight: 96
                    radius: 8
                    border.width: 1
                    border.color: palette.mid

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 4
                        Label { text: "Vulkan GPU"; font.pixelSize: 16; font.bold: true }
                        Label {
                            text: CompatibilityBridge.vulkanGpuName
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: "Vulkan " + CompatibilityBridge.vulkanApiVersion + " · "
                                  + CompatibilityBridge.gpuTierLabel
                            textFormat: Text.PlainText
                            opacity: 0.65
                            font.pixelSize: 12
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle {
                    color: palette.alternateBase
                    Layout.fillWidth: true
                    implicitHeight: 96
                    radius: 8
                    border.width: 1
                    border.color: palette.mid

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 4
                        Label { text: "DXVK / VKD3D Katmanları"; font.pixelSize: 16; font.bold: true }
                        Label {
                            text: "DXVK: " + (CompatibilityBridge.dxvkAvailable ? "Hazır" : "Kurulu değil (WineD3D yedek)")
                                  + " · VKD3D: " + (CompatibilityBridge.vkd3dAvailable ? "Hazır" : "Kurulu değil")
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: "İsteğe bağlı paketler: dxvk-mingw-git, vkd3d-proton-mingw-git"
                            textFormat: Text.PlainText
                            opacity: 0.65
                            font.pixelSize: 12
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle {
                    color: palette.alternateBase
                    Layout.fillWidth: true
                    implicitHeight: 96
                    radius: 8
                    border.width: 1
                    border.color: palette.mid

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 4
                        Label { text: "Yazma İzolasyonu (bwrap)"; font.pixelSize: 16; font.bold: true }
                        Label {
                            text: CompatibilityBridge.bwrapAvailable
                                  ? "Aktif (" + CompatibilityBridge.bwrapPath + ")"
                                  : "Kurulu değil (yalnızca Z:\\ kaldırma)"
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: "Varsayılan olarak / ve $HOME salt-okunur/gizli tutulur"
                            textFormat: Text.PlainText
                            opacity: 0.65
                            font.pixelSize: 12
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            // Profiles Section
            Label {
                visible: CompatibilityBridge.available
                text: "İzole Wine Profilleri (" + CompatibilityBridge.profileCount + ")"
                font.pixelSize: 20
                Layout.topMargin: 6
            }

            Rectangle {
                visible: CompatibilityBridge.available && CompatibilityBridge.profileCount === 0
                Layout.fillWidth: true
                implicitHeight: 68
                radius: 8
                color: palette.alternateBase
                border.width: 1
                border.color: palette.mid

                Label {
                    anchors.centerIn: parent
                    text: "Henüz profil oluşturulmadı. '+ Yeni Profil' ile default-win64 veya classic-win32 başlatabilirsiniz."
                    textFormat: Text.PlainText
                    opacity: 0.7
                }
            }

            Repeater {
                model: CompatibilityBridge.available ? CompatibilityBridge.profiles : []

                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: profileCardCol.implicitHeight + 24
                    radius: 8
                    color: palette.alternateBase
                    border.width: 1
                    border.color: modelData.auditPassed ? palette.mid : "#fb7185"

                    ColumnLayout {
                        id: profileCardCol
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Label {
                                text: modelData.profile
                                textFormat: Text.PlainText
                                font.pixelSize: 17
                                font.bold: true
                                Layout.fillWidth: true
                            }

                            Label {
                                text: modelData.auditPassed ? "Denetim: PASS" : "Denetim: UYARI"
                                font.bold: true
                            }

                            ZethropolButton {
                                text: "Denetle / Onar"
                                enabled: !CompatibilityBridge.busy
                                onClicked: CompatibilityBridge.auditProfile(modelData.profile, true)
                            }

                            ZethropolButton {
                                text: "DXVK / VKD3D"
                                enabled: !CompatibilityBridge.busy
                                onClicked: {
                                    pendingGamingProfile = modelData.profile
                                    gamingLayersDialog.open()
                                }
                            }

                            ZethropolButton {
                                text: "Kısayolları Eşitle"
                                enabled: !CompatibilityBridge.busy
                                onClicked: CompatibilityBridge.syncShortcuts(modelData.profile)
                            }

                            ZethropolButton {
                                text: "Sil"
                                enabled: !CompatibilityBridge.busy
                                onClicked: {
                                    pendingRemoveProfile = modelData.profile
                                    removeProfileDialog.open()
                                }
                            }
                        }

                        Label {
                            text: "Şablon: " + modelData.template
                                  + " · Mimari: " + modelData.effectiveArch
                                  + " (" + modelData.windowsVersion + ")"
                                  + " · Motor: " + modelData.renderer
                                  + " · Yerel Ayar: " + modelData.locale
                            textFormat: Text.PlainText
                            opacity: 0.75
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        Label {
                            text: "Rozetler: "
                                  + (modelData.zDriveIsolated ? "[OK] Z:\\ İzole" : "[UYARI] Z:\\ Açık")
                                  + "  ·  "
                                  + (modelData.homeIsolated ? "[OK] $HOME İzole" : "[UYARI] $HOME Bağlı")
                                  + "  ·  "
                                  + (modelData.turkishLocaleOk ? "[OK] Türkçe (tr-TR)" : "[UYARI] Yerel Ayar")
                                  + "  ·  "
                                  + (modelData.fontsOk ? "[OK] Yazı Tipi Eşleme" : "[UYARI] Yazı Tipi")
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            opacity: 0.85
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            // Launch .exe / .msi / .lnk panel
            Label {
                visible: CompatibilityBridge.available
                text: "Windows Uygulaması / Kurulum Çalıştır (.exe, .msi, .lnk)"
                font.pixelSize: 20
                Layout.topMargin: 8
            }

            Rectangle {
                visible: CompatibilityBridge.available
                Layout.fillWidth: true
                implicitHeight: launchCol.implicitHeight + 24
                radius: 8
                color: palette.alternateBase
                border.width: 1
                border.color: palette.mid

                ColumnLayout {
                    id: launchCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        TextField {
                            id: targetPathField
                            Layout.fillWidth: true
                            text: selectedTargetPath
                            placeholderText: "Çalıştırılacak .exe, .msi veya .lnk dosya yolu..."
                            onTextChanged: selectedTargetPath = text
                        }

                        ZethropolButton {
                            text: "Dosya Seç..."
                            onClicked: targetFileDialog.open()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        Label { text: "Profil:" }
                        ComboBox {
                            id: runProfileBox
                            Layout.preferredWidth: 200
                            model: profileModelList()
                            onCurrentTextChanged: {
                                if (currentText !== "")
                                    selectedRunProfile = currentText
                            }
                        }

                        Label { text: "Grafik Motoru:" }
                        ComboBox {
                            id: runRendererBox
                            Layout.preferredWidth: 160
                            model: ["auto", "dxvk", "wined3d"]
                            onCurrentTextChanged: selectedRenderer = currentText
                        }

                        Item { Layout.fillWidth: true }
                    }

                    CheckBox {
                        id: runSandboxCheck
                        checked: sandboxEnabled
                        text: "bubblewrap (bwrap) yazma izolasyonu aktif (önerilen)"
                        onCheckedChanged: sandboxEnabled = checked
                    }

                    Rectangle {
                        visible: !sandboxEnabled
                        Layout.fillWidth: true
                        implicitHeight: noSandboxWarn.implicitHeight + 14
                        radius: 6
                        color: palette.window
                        border.width: 1
                        border.color: "#fb7185"

                        Label {
                            id: noSandboxWarn
                            anchors.fill: parent
                            anchors.margins: 7
                            text: "Uyarı (--no-sandbox): İşletim sistemi düzeyinde bubblewrap yazma izolasyonu kapatıldı. Prefix içi Z:\\ kaldırması devam eder ancak uygulama kullanıcı izinlerinizle yerel yollara erişebilir."
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        ZethropolButton {
                            text: "Önizle (Dry-Run)"
                            enabled: !CompatibilityBridge.busy && selectedTargetPath.trim() !== ""
                            onClicked: CompatibilityBridge.previewLaunch(
                                selectedTargetPath,
                                selectedRunProfile,
                                selectedRenderer,
                                sandboxEnabled
                            )
                        }

                        ZethropolButton {
                            objectName: "installWizardPreviewBtn"
                            text: "Kurulum Öncesi Analiz"
                            enabled: !CompatibilityBridge.busy && selectedTargetPath.trim() !== ""
                            onClicked: CompatibilityBridge.previewInstallWizard(
                                selectedTargetPath,
                                selectedRunProfile
                            )
                        }

                        ZethropolButton {
                            objectName: "installWizardOpenConfirmBtn"
                            text: "Kurulumu Başlat..."
                            enabled: !CompatibilityBridge.busy && selectedTargetPath.trim() !== ""
                            onClicked: installWizardConfirmDialog.open()
                        }

                        ZethropolButton {
                            objectName: "installWizardCancelActiveBtn"
                            text: "İşlemi İptal Et"
                            tone: "danger"
                            visible: CompatibilityBridge.busy
                            onClicked: CompatibilityBridge.cancelActiveOperation()
                        }

                        ZethropolButton {
                            text: "Çalıştır"
                            highlighted: true
                            enabled: !CompatibilityBridge.busy && selectedTargetPath.trim() !== ""
                            onClicked: CompatibilityBridge.launchTarget(
                                selectedTargetPath,
                                selectedRunProfile,
                                selectedRenderer,
                                sandboxEnabled
                            )
                        }
                    }

                    Rectangle {
                        objectName: "installWizardLogBox"
                        visible: CompatibilityBridge.installLastLog !== ""
                        Layout.fillWidth: true
                        implicitHeight: installWizardLogLabel.implicitHeight + 16
                        radius: 6
                        color: palette.window
                        border.width: 1
                        border.color: "#2979FF"

                        Label {
                            id: installWizardLogLabel
                            anchors.fill: parent
                            anchors.margins: 8
                            text: CompatibilityBridge.installLastLog
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                    }

                    Rectangle {
                        visible: CompatibilityBridge.lastDryRunPlan && CompatibilityBridge.lastDryRunPlan.targetWindowsPath !== undefined && CompatibilityBridge.lastDryRunPlan.targetWindowsPath !== ""
                        Layout.fillWidth: true
                        implicitHeight: dryRunLabel.implicitHeight + 16
                        radius: 6
                        color: palette.window
                        border.width: 1
                        border.color: palette.mid

                        Label {
                            id: dryRunLabel
                            anchors.fill: parent
                            anchors.margins: 8
                            text: "Önizleme — Hedef: " + (CompatibilityBridge.lastDryRunPlan.targetWindowsPath || "")
                                  + " (" + (CompatibilityBridge.lastDryRunPlan.targetKind || "") + ")"
                                  + " · Etkin Motor: " + (CompatibilityBridge.lastDryRunPlan.effectiveRenderer || "")
                                  + " · Sandbox: " + (CompatibilityBridge.lastDryRunPlan.sandboxEnabled ? "bwrap" : "kapalı")
                                  + "\nGerekçe: " + (CompatibilityBridge.lastDryRunPlan.rendererReason || "")
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            // Runtime & Dependencies Manager Card (Stage A)
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: rtCardCol.implicitHeight + 24
                radius: 10
                color: palette.base
                border.width: 1
                border.color: palette.mid

                ColumnLayout {
                    id: rtCardCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            Layout.fillWidth: true
                            text: "Runtime ve Bağımlılıklar (Winetricks)"
                            font.pixelSize: 15
                            font.bold: true
                        }

                        ZethropolButton {
                            text: "Durumu Yükle"
                            enabled: !CompatibilityBridge.busy && selectedRunProfile !== ""
                            onClicked: CompatibilityBridge.loadRuntimeStatus(selectedRunProfile)
                        }

                        ZethropolButton {
                            visible: CompatibilityBridge.busy
                            text: "İptal Et"
                            onClicked: CompatibilityBridge.cancelActiveOperation()
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: "Seçili Prefix: " + (CompatibilityBridge.runtimeActiveProfile !== "" ? CompatibilityBridge.runtimeActiveProfile : selectedRunProfile)
                              + " · Winetricks: " + (CompatibilityBridge.winetricksAvailable
                                  ? ("Hazır (" + (CompatibilityBridge.winetricksVersion || "kurulu") + ")")
                                  : "Sorgulanmadı / Kurulu değil")
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        opacity: 0.85
                        wrapMode: Text.WordWrap
                    }

                    Repeater {
                        model: CompatibilityBridge.runtimeComponents

                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: rtRow.implicitHeight + 14
                            radius: 8
                            color: palette.window
                            border.width: 1
                            border.color: modelData.status === "installed" ? "#00E5FF"
                                        : (modelData.status === "unsupported" ? "#64748b"
                                        : (modelData.status === "error" ? "#fb7185" : "#2979FF"))

                            RowLayout {
                                id: rtRow
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 10

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        Layout.fillWidth: true
                                        text: modelData.title + " (" + modelData.id + ")"
                                        textFormat: Text.PlainText
                                        font.bold: true
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: modelData.reason && modelData.reason !== ""
                                            ? modelData.reason
                                            : modelData.description
                                        textFormat: Text.PlainText
                                        font.pixelSize: 11
                                        opacity: 0.8
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                Label {
                                    text: modelData.status === "installed" ? "KURULU"
                                        : (modelData.status === "unsupported" ? "DESTEKLENMİYOR"
                                        : (modelData.status === "error" ? "HATA" : "KURULU DEĞİL"))
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: modelData.status === "installed" ? "#00E5FF"
                                         : (modelData.status === "unsupported" ? "#94a3b8"
                                         : (modelData.status === "error" ? "#fb7185" : "#B8D8FF"))
                                }

                                ZethropolButton {
                                    text: modelData.status === "installed" ? "Yeniden Kur" : "Kur"
                                    enabled: !CompatibilityBridge.busy && modelData.supported === true
                                    onClicked: {
                                        pendingRuntimeProfile = CompatibilityBridge.runtimeActiveProfile !== "" ? CompatibilityBridge.runtimeActiveProfile : selectedRunProfile
                                        pendingRuntimeComponentId = modelData.id
                                        pendingRuntimeComponentTitle = modelData.title
                                        runtimeInstallDialog.open()
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        visible: CompatibilityBridge.runtimeLastLog !== ""
                        Layout.fillWidth: true
                        implicitHeight: rtLogLabel.implicitHeight + 14
                        radius: 6
                        color: palette.window
                        border.width: 1
                        border.color: "#2979FF"

                        Label {
                            id: rtLogLabel
                            anchors.fill: parent
                            anchors.margins: 7
                            text: CompatibilityBridge.runtimeLastLog
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            // Installed Windows Applications Inventory Card (Stage B)
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: appsCardCol.implicitHeight + 24
                radius: 10
                color: palette.base
                border.width: 1
                border.color: palette.mid

                ColumnLayout {
                    id: appsCardCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            Layout.fillWidth: true
                            text: "Windows Uygulamaları (Envanter)"
                            font.pixelSize: 15
                            font.bold: true
                        }

                        ZethropolButton {
                            text: "Uygulamaları Tara"
                            enabled: !CompatibilityBridge.busy && selectedRunProfile !== ""
                            onClicked: CompatibilityBridge.loadInstalledApps(selectedRunProfile)
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: "Seçili Prefix: " + (CompatibilityBridge.appsActiveProfile !== "" ? CompatibilityBridge.appsActiveProfile : selectedRunProfile)
                              + " · Bulunan: " + CompatibilityBridge.installedApps.length
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        opacity: 0.85
                    }

                    Repeater {
                        model: CompatibilityBridge.installedApps

                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: appRow.implicitHeight + 14
                            radius: 8
                            color: palette.window
                            border.width: 1
                            border.color: "#2979FF"

                            RowLayout {
                                id: appRow
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 8

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        Layout.fillWidth: true
                                        text: modelData.name + (modelData.version ? (" v" + modelData.version) : "")
                                        textFormat: Text.PlainText
                                        font.bold: true
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: (modelData.publisher ? (modelData.publisher + " · ") : "")
                                              + modelData.arch
                                              + (modelData.uninstall_supported ? "" : (" · Kaldırma: " + (modelData.uninstall_reason || "desteklenmiyor")))
                                        textFormat: Text.PlainText
                                        font.pixelSize: 11
                                        opacity: 0.8
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                ZethropolButton {
                                    text: "Başlat"
                                    enabled: !CompatibilityBridge.busy && modelData.launch_supported === true
                                    onClicked: CompatibilityBridge.launchInstalledApp(
                                        CompatibilityBridge.appsActiveProfile !== "" ? CompatibilityBridge.appsActiveProfile : selectedRunProfile,
                                        modelData.id
                                    )
                                }

                                ZethropolButton {
                                    text: "Kaldır"
                                    enabled: !CompatibilityBridge.busy && modelData.uninstall_supported === true
                                    onClicked: {
                                        pendingUninstallProfile = CompatibilityBridge.appsActiveProfile !== "" ? CompatibilityBridge.appsActiveProfile : selectedRunProfile
                                        pendingUninstallAppId = modelData.id
                                        pendingUninstallAppName = modelData.name
                                        pendingUninstallPreview = modelData.uninstall_preview || ""
                                        uninstallAppDialog.open()
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        visible: CompatibilityBridge.appsLastLog !== ""
                        Layout.fillWidth: true
                        implicitHeight: appsLogLabel.implicitHeight + 14
                        radius: 6
                        color: palette.window
                        border.width: 1
                        border.color: "#2979FF"

                        Label {
                            id: appsLogLabel
                            anchors.fill: parent
                            anchors.margins: 7
                            text: CompatibilityBridge.appsLastLog
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            // Prefix Tweaks & DLL Overrides Card (Stage C)
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: tweaksCardCol.implicitHeight + 24
                radius: 10
                color: palette.base
                border.width: 1
                border.color: palette.mid

                ColumnLayout {
                    id: tweaksCardCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            Layout.fillWidth: true
                            text: "Prefix İnce Ayarları (Windows Sürümü, DPI, DLL Override)"
                            font.pixelSize: 15
                            font.bold: true
                        }

                        ZethropolButton {
                            text: "Ayarları Oku"
                            enabled: !CompatibilityBridge.busy && selectedRunProfile !== ""
                            onClicked: CompatibilityBridge.loadPrefixTweaks(selectedRunProfile)
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label { text: "Windows Sürümü:"; font.pixelSize: 12 }
                        ComboBox {
                            id: tweakWinVerCombo
                            model: ["win7", "win81", "win10", "win11"]
                            currentIndex: Math.max(0, model.indexOf(CompatibilityBridge.tweaksWinVersion))
                        }
                        ZethropolButton {
                            text: "Uygula"
                            enabled: !CompatibilityBridge.busy && selectedRunProfile !== ""
                            onClicked: {
                                pendingTweakKind = "winver"
                                pendingTweakArg1 = tweakWinVerCombo.currentText
                                pendingTweakSummary = "Prefix: " + selectedRunProfile + "\nYeni Windows Sürümü: " + tweakWinVerCombo.currentText
                                tweaksConfirmDialog.open()
                            }
                        }

                        Label { text: "DPI:"; font.pixelSize: 12; Layout.leftMargin: 12 }
                        SpinBox {
                            id: tweakDpiSpin
                            from: 96
                            to: 480
                            stepSize: 24
                            value: CompatibilityBridge.tweaksDpi
                        }
                        ZethropolButton {
                            text: "Uygula"
                            enabled: !CompatibilityBridge.busy && selectedRunProfile !== ""
                            onClicked: {
                                pendingTweakKind = "dpi"
                                pendingTweakArg1 = String(tweakDpiSpin.value)
                                pendingTweakSummary = "Prefix: " + selectedRunProfile + "\nYeni DPI Değeri: " + tweakDpiSpin.value
                                tweaksConfirmDialog.open()
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        TextField {
                            id: dllNameField
                            Layout.fillWidth: true
                            placeholderText: "DLL adı (ör. d3dcompiler_47)"
                        }
                        ComboBox {
                            id: dllModeCombo
                            model: ["native,builtin", "native", "builtin", "builtin,native"]
                        }
                        ZethropolButton {
                            text: "Override Ekle"
                            enabled: !CompatibilityBridge.busy && selectedRunProfile !== "" && dllNameField.text.trim() !== ""
                            onClicked: {
                                pendingTweakKind = "dll_set"
                                pendingTweakArg1 = dllNameField.text.trim()
                                pendingTweakArg2 = dllModeCombo.currentText
                                pendingTweakSummary = "Prefix: " + selectedRunProfile + "\nDLL Override: " + pendingTweakArg1 + " = " + pendingTweakArg2
                                tweaksConfirmDialog.open()
                            }
                        }
                    }

                    Repeater {
                        model: CompatibilityBridge.tweaksDllOverrides

                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: dllRow.implicitHeight + 10
                            radius: 6
                            color: palette.window
                            border.width: 1
                            border.color: modelData.risky ? "#fb7185" : "#2979FF"

                            RowLayout {
                                id: dllRow
                                anchors.fill: parent
                                anchors.margins: 6
                                spacing: 8

                                Label {
                                    Layout.fillWidth: true
                                    text: modelData.dll + " = " + modelData.mode + (modelData.risky ? " (Çekirdek DLL uyarısı)" : "")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                }

                                ZethropolButton {
                                    text: "Kaldır"
                                    enabled: !CompatibilityBridge.busy
                                    onClicked: {
                                        pendingTweakKind = "dll_remove"
                                        pendingTweakArg1 = modelData.dll
                                        pendingTweakSummary = "Prefix: " + selectedRunProfile + "\nKaldırılacak DLL Override: " + modelData.dll
                                        tweaksConfirmDialog.open()
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        visible: CompatibilityBridge.tweaksLastLog !== ""
                        Layout.fillWidth: true
                        implicitHeight: tweaksLogLabel.implicitHeight + 14
                        radius: 6
                        color: palette.window
                        border.width: 1
                        border.color: "#2979FF"

                        Label {
                            id: tweaksLogLabel
                            anchors.fill: parent
                            anchors.margins: 7
                            text: CompatibilityBridge.tweaksLastLog
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            // Steam / Proton Integration Card (Stage D)
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: steamCardCol.implicitHeight + 24
                radius: 10
                color: palette.base
                border.width: 1
                border.color: palette.mid

                ColumnLayout {
                    id: steamCardCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            Layout.fillWidth: true
                            text: "Steam / Proton Entegrasyonu"
                            font.pixelSize: 15
                            font.bold: true
                        }

                        ZethropolButton {
                            text: "Steam'i Tara"
                            enabled: !CompatibilityBridge.busy
                            onClicked: CompatibilityBridge.loadSteamStatus()
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: CompatibilityBridge.steamStatusMessage
                              + " · Kütüphane: " + CompatibilityBridge.steamLibraries.length
                              + " · Proton: " + CompatibilityBridge.protonVersions.length
                              + " · Oyun: " + CompatibilityBridge.steamRealGames.length
                              + " · Araç: " + CompatibilityBridge.steamCompatibilityTools.length
                              + " · Runtime: " + CompatibilityBridge.steamRuntimeComponents.length
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        opacity: 0.85
                        wrapMode: Text.WordWrap
                    }

                    Label {
                        objectName: "steamRealGamesHeader"
                        Layout.fillWidth: true
                        text: "Oyun Envanteri (" + CompatibilityBridge.steamRealGames.length + ")"
                        textFormat: Text.PlainText
                        font.bold: true
                        font.pixelSize: 13
                    }

                    Label {
                        objectName: "steamRealGamesEmpty"
                        visible: CompatibilityBridge.steamRealGames.length === 0
                        Layout.fillWidth: true
                        text: "Oyun Envanteri: Kurulu bağımsız Steam oyunu bulunamadı."
                        textFormat: Text.PlainText
                        font.pixelSize: 11
                        opacity: 0.75
                    }

                    Repeater {
                        model: CompatibilityBridge.steamRealGames

                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: stGameRow.implicitHeight + 12
                            radius: 8
                            color: palette.window
                            border.width: 1
                            border.color: "#2979FF"

                            RowLayout {
                                id: stGameRow
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 8

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        Layout.fillWidth: true
                                        text: modelData.name + " (AppID: " + modelData.appid + ")"
                                        textFormat: Text.PlainText
                                        font.bold: true
                                        font.pixelSize: 13
                                        elide: Text.ElideRight
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: "Durum: " + (modelData.compatibility ? modelData.compatibility.verdict_label : "Belirsiz")
                                              + " · Proton: " + (modelData.proton_hint || "Varsayılan")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 11
                                        opacity: 0.8
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                ZethropolButton {
                                    text: "Plan Önizle"
                                    enabled: !CompatibilityBridge.busy && modelData.installed === true
                                    onClicked: CompatibilityBridge.previewSteamLaunch(modelData.appid, "")
                                }
                            }
                        }
                    }

                    Label {
                        objectName: "steamCompatToolsHeader"
                        Layout.fillWidth: true
                        text: "Uyumluluk Araçları (" + CompatibilityBridge.steamCompatibilityTools.length + ")"
                        textFormat: Text.PlainText
                        font.bold: true
                        font.pixelSize: 13
                    }

                    Label {
                        objectName: "steamCompatToolsEmpty"
                        visible: CompatibilityBridge.steamCompatibilityTools.length === 0
                        Layout.fillWidth: true
                        text: "Uyumluluk Araçları: Kurulu Proton veya uyumluluk aracı bulunamadı."
                        textFormat: Text.PlainText
                        font.pixelSize: 11
                        opacity: 0.75
                    }

                    Repeater {
                        model: CompatibilityBridge.steamCompatibilityTools

                        delegate: Label {
                            required property var modelData
                            Layout.fillWidth: true
                            text: "• " + modelData.name + " (AppID: " + modelData.appid + ") — " + (modelData.installed ? "Kurulu" : "Eksik")
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            opacity: 0.85
                        }
                    }

                    Label {
                        objectName: "steamRuntimeHeader"
                        Layout.fillWidth: true
                        text: "Çalışma Zamanı Bileşenleri (" + CompatibilityBridge.steamRuntimeComponents.length + ")"
                        textFormat: Text.PlainText
                        font.bold: true
                        font.pixelSize: 13
                    }

                    Label {
                        objectName: "steamRuntimeEmpty"
                        visible: CompatibilityBridge.steamRuntimeComponents.length === 0
                        Layout.fillWidth: true
                        text: "Çalışma Zamanı Bileşenleri: Kurulu Steam Linux Runtime bileşeni bulunamadı."
                        textFormat: Text.PlainText
                        font.pixelSize: 11
                        opacity: 0.75
                    }

                    Repeater {
                        model: CompatibilityBridge.steamRuntimeComponents

                        delegate: Label {
                            required property var modelData
                            Layout.fillWidth: true
                            text: "• " + modelData.name + " (AppID: " + modelData.appid + ") — " + (modelData.installed ? "Kurulu" : "Eksik")
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            opacity: 0.85
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            objectName: "protonManagerHeader"
                            Layout.fillWidth: true
                            text: "Proton / GE-Proton Sürüm Yöneticisi (" + CompatibilityBridge.protonVersions.length + ")"
                            textFormat: Text.PlainText
                            font.bold: true
                            font.pixelSize: 13
                        }

                        ZethropolButton {
                            text: "GE-Proton Sürümlerini Getir"
                            enabled: !CompatibilityBridge.busy
                            onClicked: CompatibilityBridge.loadGeProtonReleases()
                        }
                    }

                    Repeater {
                        model: CompatibilityBridge.protonVersions

                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 8

                            Label {
                                Layout.fillWidth: true
                                text: "• " + modelData.name + " [" + modelData.source + "] — " + (modelData.valid ? "Doğrulandı" : "Eksik/Geçersiz")
                                textFormat: Text.PlainText
                                font.pixelSize: 11
                                opacity: 0.85
                                elide: Text.ElideRight
                            }

                            ZethropolButton {
                                visible: modelData.removable === true
                                text: "Kaldır"
                                tone: "danger"
                                enabled: !CompatibilityBridge.busy
                                onClicked: {
                                    pendingProtonActionKind = "remove"
                                    pendingProtonTarget = modelData.name
                                    protonActionConfirmDialog.open()
                                }
                            }
                        }
                    }

                    Repeater {
                        model: CompatibilityBridge.geProtonReleases

                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 8

                            Label {
                                Layout.fillWidth: true
                                text: "↓ " + modelData.tag + " (" + Math.round((modelData.size_bytes || 0) / (1024 * 1024)) + " MB · Checksum: " + (modelData.checksum_algo || "yok") + ")"
                                textFormat: Text.PlainText
                                font.pixelSize: 11
                                opacity: 0.85
                            }

                            ZethropolButton {
                                text: "İndir ve Kur..."
                                enabled: !CompatibilityBridge.busy
                                onClicked: {
                                    pendingProtonActionKind = "install"
                                    pendingProtonTarget = modelData.tag
                                    protonActionConfirmDialog.open()
                                }
                            }
                        }
                    }

                    Label {
                        objectName: "compatMappingHeader"
                        Layout.fillWidth: true
                        text: "Oyun Bazlı CompatToolMapping — Salt Okunur (" + CompatibilityBridge.compatToolMappings.length + ")"
                        textFormat: Text.PlainText
                        font.bold: true
                        font.pixelSize: 13
                    }

                    Label {
                        objectName: "compatMappingEmpty"
                        visible: CompatibilityBridge.compatToolMappings.length === 0
                        Layout.fillWidth: true
                        text: "Oyun bazlı özel Proton eşleştirmesi bulunamadı (Steam varsayılan uyumluluk ayarı geçerlidir)."
                        textFormat: Text.PlainText
                        font.pixelSize: 11
                        opacity: 0.75
                    }

                    Repeater {
                        model: CompatibilityBridge.compatToolMappings

                        delegate: Label {
                            required property var modelData
                            Layout.fillWidth: true
                            text: "• " + modelData.game_name + " (AppID: " + modelData.appid + ") → " + modelData.tool_name
                                  + " [" + (modelData.source === "steam_default" ? "Varsayılan" : "Oyun Özel") + "] — "
                                  + (modelData.tool_available ? "Mevcut" : ("UYARI: " + modelData.warning))
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            color: modelData.tool_available ? palette.text : "#fb7185"
                            wrapMode: Text.WordWrap
                        }
                    }

                    Rectangle {
                        visible: CompatibilityBridge.protonLastLog !== ""
                        Layout.fillWidth: true
                        implicitHeight: protonLogLabel.implicitHeight + 14
                        radius: 6
                        color: palette.window
                        border.width: 1
                        border.color: "#2979FF"

                        Label {
                            id: protonLogLabel
                            anchors.fill: parent
                            anchors.margins: 7
                            text: CompatibilityBridge.protonLastLog
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }

                    Rectangle {
                        visible: CompatibilityBridge.steamLastLog !== ""
                        Layout.fillWidth: true
                        implicitHeight: steamLogLabel.implicitHeight + 14
                        radius: 6
                        color: palette.window
                        border.width: 1
                        border.color: "#2979FF"

                        Label {
                            id: steamLogLabel
                            anchors.fill: parent
                            anchors.margins: 7
                            text: CompatibilityBridge.steamLastLog
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
        }
    }
}
