import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: appDialog
    objectName: "appLibraryDialog"
    title: "Uygulama Kütüphanesi ve Yönetimi"
    modal: true
    width: Math.min(720, parent ? parent.width - 40 : 720)
    height: Math.min(540, parent ? parent.height - 40 : 540)
    anchors.centerIn: Overlay.overlay
    padding: 16

    required property var controller
    property string targetDeviceId: ""
    property string searchQuery: ""
    property string filterType: "all" // "all" | "user" | "system"
    property var selectedApp: null
    property var appItems: []

    function refreshList() {
        if (controller && targetDeviceId.length > 0) {
            appItems = controller.deviceApps(targetDeviceId, searchQuery, filterType)
        } else {
            appItems = []
        }
    }

    onOpened: refreshList()

    Connections {
        target: appDialog.controller
        function onAppsChanged(devId) {
            if (devId === appDialog.targetDeviceId) {
                appDialog.refreshList()
            }
        }
    }

    background: Rectangle {
        radius: 14
        color: "#080E29"
        border.width: 1
        border.color: "#2A448A"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        // Search & Filter bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            TextField {
                Layout.fillWidth: true
                placeholderText: "Uygulama adı veya paket adı ara..."
                color: "#EAF2FF"
                onTextChanged: {
                    appDialog.searchQuery = text
                    appDialog.refreshList()
                }
                background: Rectangle {
                    radius: 8
                    color: "#0E173D"
                    border.width: 1
                    border.color: "#2A448A"
                }
            }
            ZethropolButton {
                text: "Tümü"
                tone: appDialog.filterType === "all" ? "primary" : "secondary"
                implicitHeight: 30
                onClicked: { appDialog.filterType = "all"; appDialog.refreshList() }
            }
            ZethropolButton {
                text: "Kullanıcı"
                tone: appDialog.filterType === "user" ? "primary" : "secondary"
                implicitHeight: 30
                onClicked: { appDialog.filterType = "user"; appDialog.refreshList() }
            }
            ZethropolButton {
                text: "Sistem"
                tone: appDialog.filterType === "system" ? "primary" : "secondary"
                implicitHeight: 30
                onClicked: { appDialog.filterType = "system"; appDialog.refreshList() }
            }
            ZethropolButton {
                text: "Yenile"
                tone: "primary"
                implicitHeight: 30
                onClicked: if (appDialog.controller && appDialog.targetDeviceId.length > 0) appDialog.controller.refreshDeviceApps(appDialog.targetDeviceId)
            }
        }

        // Split: App Library (left) + App Management Workspace (right)
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 10
                color: "#050818"
                border.width: 1
                border.color: "#2A448A"
                clip: true

                Text {
                    anchors.centerIn: parent
                    visible: appDialog.appItems.length === 0
                    text: "Yüklü uygulama bulunamadı (cihaz çevrimdışı veya ADB eksik olabilir)"
                    textFormat: Text.PlainText
                    color: "#9BB8DE"
                    font.pixelSize: 12
                }

                ListView {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 6
                    model: appDialog.appItems
                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 50
                        radius: 8
                        color: (appDialog.selectedApp && appDialog.selectedApp.packageName === modelData.packageName) ? "#17275E" : "#0E173D"
                        border.width: 1
                        border.color: (appDialog.selectedApp && appDialog.selectedApp.packageName === modelData.packageName) ? "#00E5FF" : "#2A448A"

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 8
                            Rectangle {
                                width: 30; height: 30; radius: 6; color: "#050818"
                                border.width: 1; border.color: "#2A448A"
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.displayName ? modelData.displayName.slice(0, 1).toUpperCase() : "A"
                                    textFormat: Text.PlainText
                                    color: "#00E5FF"; font.bold: true
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 1
                                Text {
                                    text: modelData.displayName + (modelData.isSystemApp ? " [Sistem]" : " [Kullanıcı]")
                                    textFormat: Text.PlainText
                                    color: "#EAF2FF"; font.pixelSize: 12; font.bold: true
                                    elide: Text.ElideRight; Layout.fillWidth: true
                                }
                                Text {
                                    text: modelData.packageName
                                    textFormat: Text.PlainText
                                    color: "#9BB8DE"; font.pixelSize: 10
                                    elide: Text.ElideRight; Layout.fillWidth: true
                                }
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: appDialog.selectedApp = modelData
                        }
                    }
                }
            }

            // Right: Selected App Workspace + APK install
            Rectangle {
                Layout.preferredWidth: 240
                Layout.fillHeight: true
                radius: 10
                color: "#050818"
                border.width: 1
                border.color: "#2A448A"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    Text {
                        text: appDialog.selectedApp ? appDialog.selectedApp.displayName : "Uygulama Seçin"
                        textFormat: Text.PlainText
                        color: "#00E5FF"; font.pixelSize: 14; font.bold: true
                        wrapMode: Text.WordWrap; Layout.fillWidth: true
                    }
                    Text {
                        visible: appDialog.selectedApp !== null
                        text: appDialog.selectedApp ? (appDialog.selectedApp.packageName + "\nTür: " + (appDialog.selectedApp.isSystemApp ? "Sistem" : "Kullanıcı")) : ""
                        textFormat: Text.PlainText
                        color: "#C6D8F0"; font.pixelSize: 11
                        wrapMode: Text.WordWrap; Layout.fillWidth: true
                    }
                    ZethropolButton {
                        text: "Uygulamayı Aç"
                        tone: "primary"
                        Layout.fillWidth: true
                        enabled: appDialog.selectedApp !== null
                        onClicked: if (appDialog.controller) appDialog.controller.launchDeviceApp(appDialog.targetDeviceId, appDialog.selectedApp.packageName)
                    }
                    ZethropolButton {
                        text: "Kaldır"
                        tone: "danger"
                        Layout.fillWidth: true
                        enabled: appDialog.selectedApp !== null
                        onClicked: uninstallConfirmDialog.open()
                    }

                    Item { Layout.fillHeight: true }

                    TextField {
                        id: apkPathField
                        Layout.fillWidth: true
                        placeholderText: "Yerel .apk yolu..."
                        color: "#EAF2FF"
                        background: Rectangle { radius: 8; color: "#0E173D"; border.width: 1; border.color: "#2A448A" }
                    }
                    ZethropolButton {
                        text: "APK Yükle"
                        Layout.fillWidth: true
                        enabled: apkPathField.text.length > 0
                        onClicked: apkInstallConfirmDialog.open()
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            ZethropolButton {
                text: "Kapat"
                onClicked: appDialog.close()
            }
        }
    }

    Dialog {
        id: uninstallConfirmDialog
        title: "Uygulamayı Kaldır"
        modal: true
        width: 400
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Text {
            width: uninstallConfirmDialog.availableWidth
            text: appDialog.selectedApp
                  ? (appDialog.selectedApp.isSystemApp
                     ? "UYARI: Bu bir SİSTEM uygulamasıdır (" + appDialog.selectedApp.packageName + "). Kaldırmak cihaz kararlılığını bozabilir. Yine de devam edilsin mi?"
                     : appDialog.selectedApp.displayName + " kaldırılacak. Onaylıyor musunuz?")
                  : ""
            textFormat: Text.PlainText
            color: "#EAF2FF"
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (appDialog.controller && appDialog.selectedApp) {
                appDialog.controller.uninstallDeviceApp(
                    appDialog.targetDeviceId,
                    appDialog.selectedApp.packageName,
                    true,
                    appDialog.selectedApp.isSystemApp)
            }
        }
    }

    Dialog {
        id: apkInstallConfirmDialog
        title: "APK Yükleme Onayı"
        modal: true
        width: 420
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Text {
            width: apkInstallConfirmDialog.availableWidth
            text: "APK yüklemeden önce imzası doğrulanmadı. " + apkPathField.text + " dosyasını kurmak istiyor musunuz?"
            textFormat: Text.PlainText
            color: "#EAF2FF"
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (appDialog.controller && apkPathField.text.length > 0) {
                appDialog.controller.installDeviceApk(appDialog.targetDeviceId, apkPathField.text, true)
            }
        }
    }
}
