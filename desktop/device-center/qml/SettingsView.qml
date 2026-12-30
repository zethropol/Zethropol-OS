import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    objectName: "settingsView"

    property var controller: null
    property var tray: null
    property int activeCategory: 0
    property string feedbackMessage: ""
    property bool feedbackIsError: false

    readonly property var cfg: controller ? controller.appSettings : ({})
    readonly property var wsModel: controller ? controller.workspaceLayoutModel : null

    signal openWorkspaceRequested(string workspaceName)
    signal openNotificationsRequested()

    function handleResult(res, successMsg) {
        if (!res || !res.ok) {
            feedbackIsError = true
            feedbackMessage = (res && res.error) ? res.error : "Ayar kaydedilemedi."
        } else {
            feedbackIsError = false
            feedbackMessage = successMsg
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 12

        // Left category navigation rail
        Rectangle {
            Layout.preferredWidth: root.width >= 760 ? 200 : 150
            Layout.fillHeight: true
            radius: 12
            color: "#091029"
            border.color: "#1E336B"
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 6

                Label {
                    text: "Ayarlar"
                    color: "#EAF2FF"
                    font.pixelSize: 15
                    font.bold: true
                    Layout.bottomMargin: 4
                }

                Repeater {
                    model: [
                        "Genel",
                        "Görünüm",
                        "Cihazlar & Bağlantılar",
                        "Bildirimler",
                        "Dosya Aktarımı",
                        "Performans & İzleme",
                        "Gizlilik & Güvenlik",
                        "Gelişmiş"
                    ]
                    delegate: ZethropolButton {
                        required property int index
                        required property string modelData
                        Layout.fillWidth: true
                        implicitHeight: 32
                        text: modelData
                        tone: root.activeCategory === index ? "primary" : "secondary"
                        onClicked: root.activeCategory = index
                    }
                }

                Item { Layout.fillHeight: true }
            }
        }

        // Right scrollable category content
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            // Honest save/error feedback banner
            Rectangle {
                objectName: "settingsFeedbackBanner"
                visible: root.feedbackMessage.length > 0
                Layout.fillWidth: true
                implicitHeight: fbText.implicitHeight + 14
                radius: 8
                color: root.feedbackIsError ? "#3B1219" : "#0F2942"
                border.color: root.feedbackIsError ? "#EF4444" : "#38BDF8"
                border.width: 1

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 7
                    spacing: 8
                    Label {
                        id: fbText
                        Layout.fillWidth: true
                        text: root.feedbackMessage
                        color: "#F8FAFC"
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }
                    Button {
                        text: "×"
                        implicitWidth: 24
                        implicitHeight: 24
                        onClicked: root.feedbackMessage = ""
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 14
                color: "#080E29"
                border.color: "#2A448A"
                border.width: 1

                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 16
                    clip: true

                    ColumnLayout {
                        width: parent.width - 12
                        spacing: 12

                        // 0. Genel
                        ColumnLayout {
                            visible: root.activeCategory === 0
                            Layout.fillWidth: true
                            spacing: 10

                            Label { text: "Genel Tercihler"; color: "#EAF2FF"; font.pixelSize: 15; font.bold: true }

                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: "Varsayılan açılış sekmesi:"; color: "#CBD5E1"; Layout.fillWidth: true }
                                ComboBox {
                                    id: defaultTabCombo
                                    model: ["devices", "interaction", "security", "history"]
                                    currentIndex: Math.max(0, model.indexOf(root.cfg.defaultWorkspaceTab || "devices"))
                                    onActivated: {
                                        if (root.controller) {
                                            root.handleResult(
                                                root.controller.updateGeneralSettings(
                                                    currentText,
                                                    root.cfg.historyDefaultViewMode || "timeline",
                                                    root.cfg.rememberWindowSize !== false),
                                                "Genel ayarlar kaydedildi.")
                                        }
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: "İşlem geçmişi varsayılan görünümü:"; color: "#CBD5E1"; Layout.fillWidth: true }
                                ComboBox {
                                    model: ["timeline", "list"]
                                    currentIndex: Math.max(0, model.indexOf(root.cfg.historyDefaultViewMode || "timeline"))
                                    onActivated: {
                                        if (root.controller) {
                                            root.handleResult(
                                                root.controller.updateGeneralSettings(
                                                    root.cfg.defaultWorkspaceTab || "devices",
                                                    currentText,
                                                    root.cfg.rememberWindowSize !== false),
                                                "Geçmiş görünüm tercihi kaydedildi.")
                                        }
                                    }
                                }
                            }

                            CheckBox {
                                text: "Pencere boyutunu hatırla"
                                checked: root.cfg.rememberWindowSize !== false
                                onToggled: {
                                    if (root.controller) {
                                        root.handleResult(
                                            root.controller.updateGeneralSettings(
                                                root.cfg.defaultWorkspaceTab || "devices",
                                                root.cfg.historyDefaultViewMode || "timeline",
                                                checked),
                                            "Pencere tercihi kaydedildi.")
                                    }
                                }
                            }

                            CheckBox {
                                text: "Sistem başlangıcında otomatik başlat (tepside küçültülmüş)"
                                checked: root.controller ? root.controller.autostartEnabled() : false
                                onToggled: {
                                    if (root.controller) {
                                        root.handleResult(
                                            root.controller.setAutostartEnabled(checked),
                                            checked ? "Otomatik başlatma etkinleştirildi." : "Otomatik başlatma kapatıldı.")
                                    }
                                }
                            }
                        }

                        // 1. Görünüm (delegates to WorkspaceLayoutModel & TrayController)
                        ColumnLayout {
                            visible: root.activeCategory === 1
                            Layout.fillWidth: true
                            spacing: 10

                            Label { text: "Görünüm ve Sistem Tepsisi"; color: "#EAF2FF"; font.pixelSize: 15; font.bold: true }

                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: "Çalışma alanı görünüm modu:"; color: "#CBD5E1"; Layout.fillWidth: true }
                                ComboBox {
                                    model: ["auto", "detailed", "compact"]
                                    currentIndex: root.wsModel ? Math.max(0, model.indexOf(root.wsModel.viewMode)) : 0
                                    onActivated: {
                                        if (root.wsModel) {
                                            root.wsModel.setViewModeFromQml(currentText)
                                            root.feedbackIsError = false
                                            root.feedbackMessage = "Çalışma alanı görünümü güncellendi."
                                        }
                                    }
                                }
                            }

                            CheckBox {
                                text: "Pencere kapatıldığında sistem tepsisine küçült"
                                enabled: root.tray !== null
                                checked: root.tray ? root.tray.minimizeToTrayOnClose : true
                                onToggled: if (root.tray) root.tray.minimizeToTrayOnClose = checked
                            }
                            CheckBox {
                                text: "Uygulamayı tepside küçültülmüş başlat"
                                enabled: root.tray !== null
                                checked: root.tray ? root.tray.startMinimizedToTray : false
                                onToggled: if (root.tray) root.tray.startMinimizedToTray = checked
                            }
                            CheckBox {
                                text: "Tepsi durum göstergelerini göster"
                                enabled: root.tray !== null
                                checked: root.tray ? root.tray.showStatusIndicators : true
                                onToggled: if (root.tray) root.tray.showStatusIndicators = checked
                            }
                            CheckBox {
                                text: "Tepsi okunmamış bildirim rozetini göster"
                                enabled: root.tray !== null
                                checked: root.tray ? root.tray.showUnreadBadge : true
                                onToggled: if (root.tray) root.tray.showUnreadBadge = checked
                            }
                        }

                        // 2. Cihazlar & Bağlantılar
                        ColumnLayout {
                            visible: root.activeCategory === 2
                            Layout.fillWidth: true
                            spacing: 10

                            Label { text: "Cihazlar ve Bağlantılar"; color: "#EAF2FF"; font.pixelSize: 15; font.bold: true }
                            Label {
                                Layout.fillWidth: true
                                text: "Cihaz bazlı bağlantı yöntemi ve izinler her cihazın kendi kaydında saklanır; global ayarlar cihaz tercihlerini ezmez. İzin ve güven değişiklikleri Güvenlik Merkezi onay akışından geçer."
                                color: "#94A3B8"
                                font.pixelSize: 12
                                wrapMode: Text.Wrap
                            }
                            RowLayout {
                                spacing: 8
                                ZethropolButton {
                                    text: "Cihazlar Sekmesine Git"
                                    tone: "primary"
                                    onClicked: root.openWorkspaceRequested("devices")
                                }
                                ZethropolButton {
                                    text: "Güvenlik Merkezi'ni Aç"
                                    tone: "secondary"
                                    onClicked: root.openWorkspaceRequested("security")
                                }
                            }
                        }

                        // 3. Bildirimler (delegates to NotificationService)
                        ColumnLayout {
                            visible: root.activeCategory === 3
                            Layout.fillWidth: true
                            spacing: 10

                            Label { text: "Bildirim Tercihleri"; color: "#EAF2FF"; font.pixelSize: 15; font.bold: true }

                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: "Aktif bildirim profili:"; color: "#CBD5E1"; Layout.fillWidth: true }
                                ComboBox {
                                    model: ["normal", "silent", "do_not_disturb", "auto"]
                                    currentIndex: {
                                        if (!root.controller) return 0
                                        if (!root.controller.isManualNotificationProfile) return 3
                                        var idx = model.indexOf(root.controller.activeNotificationProfile)
                                        return idx >= 0 ? idx : 0
                                    }
                                    onActivated: {
                                        if (root.controller) {
                                            root.controller.setNotificationProfile(currentText)
                                            root.feedbackIsError = false
                                            root.feedbackMessage = "Bildirim profili güncellendi."
                                        }
                                    }
                                }
                            }

                            ZethropolButton {
                                text: "Bildirim Merkezi'ni Aç"
                                tone: "secondary"
                                onClicked: root.openNotificationsRequested()
                            }
                        }

                        // 4. Dosya Aktarımı
                        ColumnLayout {
                            visible: root.activeCategory === 4
                            Layout.fillWidth: true
                            spacing: 10

                            Label { text: "Dosya Aktarımı Tercihleri"; color: "#EAF2FF"; font.pixelSize: 15; font.bold: true }

                            TextField {
                                id: downloadDirField
                                Layout.fillWidth: true
                                placeholderText: "Varsayılan indirme klasörü (boş = sistem varsayılanı)"
                                text: root.cfg.defaultDownloadDir || ""
                            }

                            CheckBox {
                                id: confirmOverwriteCheck
                                text: "Hedef dosya varsa üzerine yazma onayı iste (Önerilen)"
                                checked: root.cfg.alwaysConfirmOverwrite !== false
                            }

                            CheckBox {
                                id: showTransferWinCheck
                                text: "Aktarım kuyruğa eklendiğinde Aktarım Penceresini aç"
                                checked: root.cfg.showTransferWindowOnEnqueue !== false
                            }

                            ZethropolButton {
                                text: "Aktarım Ayarlarını Kaydet"
                                tone: "primary"
                                onClicked: {
                                    if (root.controller) {
                                        root.handleResult(
                                            root.controller.updateTransferSettings(
                                                downloadDirField.text,
                                                confirmOverwriteCheck.checked,
                                                showTransferWinCheck.checked),
                                            "Dosya aktarımı ayarları kaydedildi.")
                                    }
                                }
                            }
                        }

                        // 5. Performans & İzleme
                        ColumnLayout {
                            visible: root.activeCategory === 5
                            Layout.fillWidth: true
                            spacing: 10

                            Label { text: "Performans ve İzleme Eşikleri"; color: "#EAF2FF"; font.pixelSize: 15; font.bold: true }

                            GridLayout {
                                columns: 2
                                columnSpacing: 12
                                rowSpacing: 8

                                Label { text: "CPU Yüksek Uyarı (%50–100):"; color: "#CBD5E1" }
                                SpinBox { id: cpuSpin; from: 50; to: 100; value: Math.round(root.cfg.cpuHighPercent || 85) }

                                Label { text: "RAM Yüksek Uyarı (%50–100):"; color: "#CBD5E1" }
                                SpinBox { id: ramSpin; from: 50; to: 100; value: Math.round(root.cfg.ramHighPercent || 85) }

                                Label { text: "Düşük Pil Uyarısı (%5–50):"; color: "#CBD5E1" }
                                SpinBox { id: batSpin; from: 5; to: 50; value: root.cfg.batteryLowPercent || 15 }

                                Label { text: "Pil Sıcaklık Uyarısı (35–65 °C):"; color: "#CBD5E1" }
                                SpinBox { id: tempSpin; from: 35; to: 65; value: Math.round(root.cfg.batteryTempHighC || 45) }

                                Label { text: "Depolama Uyarısı (%60–99):"; color: "#CBD5E1" }
                                SpinBox { id: storSpin; from: 60; to: 99; value: Math.round(root.cfg.storageHighPercent || 90) }

                                Label { text: "İzleme Aralığı (3–60 sn):"; color: "#CBD5E1" }
                                SpinBox { id: intSpin; from: 3; to: 60; value: root.cfg.monitoringIntervalSeconds || 5 }
                            }

                            ZethropolButton {
                                text: "Performans Eşikleri Kaydet"
                                tone: "primary"
                                onClicked: {
                                    if (root.controller) {
                                        root.handleResult(
                                            root.controller.updatePerformanceSettings(
                                                cpuSpin.value, ramSpin.value, batSpin.value,
                                                tempSpin.value, storSpin.value, intSpin.value),
                                            "Performans eşikleri kaydedildi ve uygulandı.")
                                    }
                                }
                            }
                        }

                        // 6. Gizlilik & Güvenlik
                        ColumnLayout {
                            visible: root.activeCategory === 6
                            Layout.fillWidth: true
                            spacing: 10

                            Label { text: "Gizlilik ve Güvenlik"; color: "#EAF2FF"; font.pixelSize: 15; font.bold: true }
                            Label {
                                Layout.fillWidth: true
                                text: "Pano eşitleme durumu: " + (root.controller && root.controller.clipboardSyncEnabled ? "Etkin" : "Kapalı (Varsayılan)")
                                color: "#38BDF8"
                                font.pixelSize: 12
                            }
                            Label {
                                Layout.fillWidth: true
                                text: "Güvenlik olayları (security_events.json), cihaz güveni ve izinler normal ayar sıfırlama işleminden etkilenmez. Pano metni, özel anahtarlar ve kimlik doğrulama sırları diske yazılmaz."
                                color: "#94A3B8"
                                font.pixelSize: 12
                                wrapMode: Text.Wrap
                            }
                            ZethropolButton {
                                text: "Güvenlik Merkezi'ni Aç"
                                tone: "primary"
                                onClicked: root.openWorkspaceRequested("security")
                            }
                        }

                        // 7. Gelişmiş
                        ColumnLayout {
                            visible: root.activeCategory === 7
                            Layout.fillWidth: true
                            spacing: 10

                            Label { text: "Gelişmiş Ayarlar"; color: "#EAF2FF"; font.pixelSize: 15; font.bold: true }

                            CheckBox {
                                text: "Tanılama günlüğünü etkinleştir (Gizli veriler asla yazılmaz)"
                                checked: root.cfg.diagnosticsLoggingEnabled === true
                                onToggled: {
                                    if (root.controller) {
                                        root.handleResult(
                                            root.controller.updateAdvancedSettings(checked),
                                            "Gelişmiş ayarlar güncellendi.")
                                    }
                                }
                            }

                            ZethropolButton {
                                text: "Ayarları Varsayılana Sıfırla"
                                tone: "danger"
                                onClicked: resetConfirmDialog.open()
                            }
                        }
                    }
                }
            }
        }
    }

    // Explicit reset confirmation dialog (resets ONLY app_settings.json)
    Dialog {
        id: resetConfirmDialog
        objectName: "settingsResetConfirmDialog"
        title: "Ayarları Varsayılana Sıfırla"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 440
        padding: 16

        background: Rectangle {
            color: "#0B132B"
            border.color: "#2A448A"
            radius: 12
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 12
            Label {
                Layout.fillWidth: true
                text: "Yalnızca genel/aktarım/performans/gelişmiş uygulama tercihleri (app_settings.json) sıfırlanacak. Güvenilir cihazlar, izinler, güvenlik günlüğü ve aktarım geçmişi korunacaktır. Devam edilsin mi?"
                color: "#EAF2FF"
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: "İptal"; onClicked: resetConfirmDialog.close() }
                Button {
                    text: "Sıfırla"
                    onClicked: {
                        resetConfirmDialog.close()
                        if (root.controller) {
                            root.handleResult(
                                root.controller.resetAppSettingsConfirmed(true),
                                "Uygulama ayarları varsayılana sıfırlandı.")
                        }
                    }
                }
            }
        }
    }
}
