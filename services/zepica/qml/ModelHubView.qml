import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: hub
    objectName: "zepicaModelHubView"

    property var catalogEntries: ZepicaBridge.modelCatalogEntries()

    function refreshCatalog() {
        ZepicaBridge.refreshModelCatalog()
        catalogEntries = ZepicaBridge.modelCatalogEntries()
    }

    Connections {
        target: ZepicaBridge
        function onModelCatalogChanged() {
            hub.catalogEntries = ZepicaBridge.modelCatalogEntries()
        }
    }

    function installLabel(entry) {
        if (entry.installationStatus === "not_installed") return "Not Installed"
        if (entry.installationStatus === "incomplete") return "Incomplete"
        if (entry.installationStatus === "size_mismatch") return "Size Mismatch"
        if (entry.installationStatus === "hash_mismatch") return "Hash Mismatch"
        if (entry.filesInstalled) return "Installed"
        return "Unknown"
    }

    function licenseLabel(entry) {
        if (entry.licenseVerified) return "License Verified"
        if (entry.licenseVerificationStatus === "pending_review") return "License Pending Review"
        if (entry.licenseVerificationStatus === "restricted") return "License Restricted"
        if (entry.licenseVerificationStatus === "rejected") return "License Rejected"
        return "License Unknown"
    }

    function backendLabel(entry) {
        if (entry.backendStatus === "compatible") return "Backend Compatible"
        if (entry.backendStatus === "incompatible") return "Backend Incompatible"
        return "Backend Unknown"
    }

    function resourceLabel(entry) {
        if (entry.resourceStatus === "sufficient") return "Resources OK"
        if (entry.resourceStatus === "insufficient") return "Insufficient Resources"
        return "Resources Unknown"
    }

    function commercialLabel(entry) {
        if (entry.commercialUseStatus === "allowed") return "Ticari: İzinli"
        if (entry.commercialUseStatus === "allowed_with_restrictions") return "Ticari: Kısıtlamalı İzin"
        if (entry.commercialUseStatus === "restricted") return "Ticari: Kısıtlı"
        if (entry.commercialUseStatus === "non_commercial") return "Ticari: Ticari Değil"
        if (entry.declaredCommercialUseStatus === "allowed_with_restrictions") {
            return "Ticari: Doğrulanmamış (Kısıtlamalı)"
        }
        return "Ticari: Doğrulanmamış"
    }

    function diskSizeLabel(entry) {
        if (!entry.expectedSizeBytes || entry.expectedSizeBytes <= 0) return "Belirlenmedi"
        return (entry.expectedSizeBytes / 1000000000.0).toFixed(2) + " GB"
    }

    function executionPathLabel(entry) {
        if (entry.executionPath === "gpu_only") return "GPU Only"
        if (entry.executionPath === "hybrid_cpu_offload") return "Hybrid CPU Offload"
        if (entry.executionPath === "cpu_only") return "CPU Only"
        return "Çalışma Yolu: Unknown"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: ZepicaTheme.spacingMd

        // Top Header & Honest Status Banners
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight + ZepicaTheme.spacingMd * 2
            radius: ZepicaTheme.radiusLg
            color: ZepicaTheme.bgSurface
            border.width: 1
            border.color: ZepicaTheme.borderSubtle

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.margins: ZepicaTheme.spacingMd
                spacing: ZepicaTheme.spacingXs

                RowLayout {
                    Layout.fillWidth: true
                    spacing: ZepicaTheme.spacingSm

                    Text {
                        Layout.fillWidth: true
                        text: "Model Hub — Katalog ve Manuel Seçim"
                        textFormat: Text.PlainText
                        color: ZepicaTheme.textPrimary
                        font.pixelSize: 17
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    Text {
                        objectName: "modelHubSelectedLabel"
                        text: "Seçili: " + ZepicaBridge.selectedModelId
                        textFormat: Text.PlainText
                        color: ZepicaTheme.accentPrimary
                        font.pixelSize: 12
                        font.bold: true
                    }

                    ZethropolButton {
                        text: "Yenile"
                        tone: "tertiary"
                        implicitHeight: 28
                        onClicked: hub.refreshCatalog()
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: "İndirilebilir modeller açık kullanıcı onayıyla buradan indirilebilir; kurulu modeller SHA-256 ve lisans doğrulamasıyla kontrol edilir."
                    textFormat: Text.PlainText
                    color: ZepicaTheme.textSecondary
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: ZepicaBridge.modelDownloadActive || ZepicaBridge.modelDownloadStatus.length > 0
                    spacing: ZepicaTheme.spacingSm

                    ProgressBar {
                        visible: ZepicaBridge.modelDownloadActive
                        Layout.preferredWidth: 160
                        from: 0
                        to: 100
                        value: ZepicaBridge.modelDownloadProgress
                    }

                    Text {
                        Layout.fillWidth: true
                        text: ZepicaBridge.modelDownloadActive
                            ? (ZepicaBridge.modelDownloadStatus + " (%" + ZepicaBridge.modelDownloadProgress + ")")
                            : ZepicaBridge.modelDownloadStatus
                        textFormat: Text.PlainText
                        color: ZepicaTheme.accentPrimary
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }

                    ZethropolButton {
                        visible: ZepicaBridge.modelDownloadActive
                        text: "İptal"
                        tone: "tertiary"
                        implicitHeight: 26
                        onClicked: ZepicaBridge.cancelModelDownload()
                    }
                }
            }
        }

        // Model Catalog List
        ListView {
            id: catalogList
            objectName: "zepicaModelCatalogList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: ZepicaTheme.spacingSm
            clip: true
            model: hub.catalogEntries

            delegate: Rectangle {
                required property var modelData

                readonly property bool isSelected: ZepicaBridge.selectedModelId === modelData.modelId

                width: catalogList.width
                implicitHeight: cardCol.implicitHeight + ZepicaTheme.spacingMd * 2
                radius: ZepicaTheme.radiusLg
                color: ZepicaTheme.bgSurface
                border.width: 1
                border.color: isSelected ? ZepicaTheme.accentPrimary : ZepicaTheme.borderSubtle

                ColumnLayout {
                    id: cardCol
                    anchors.fill: parent
                    anchors.margins: ZepicaTheme.spacingMd
                    spacing: ZepicaTheme.spacingSm

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: ZepicaTheme.spacingSm

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Text {
                                Layout.fillWidth: true
                                text: modelData.displayName + " (" + modelData.modelId + ")"
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textPrimary
                                font.pixelSize: 14
                                font.bold: true
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "Aile: " + modelData.modelFamily
                                      + " • Sürüm: " + modelData.modelVersion
                                      + " • Lisans: " + modelData.licenseId
                                      + " • Disk: " + hub.diskSizeLabel(modelData)
                                      + " • Min RAM/VRAM: " + modelData.minimumRamMb + "/" + modelData.minimumVramMb + " MB"
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                        }

                        ZethropolButton {
                            objectName: "downloadModel_" + modelData.modelId
                            visible: (!modelData.filesInstalled || modelData.installationStatus === "incomplete")
                                     && modelData.downloadSupported
                            text: (ZepicaBridge.modelDownloadActive && ZepicaBridge.downloadingModelId === modelData.modelId)
                                ? ("İndiriliyor %" + ZepicaBridge.modelDownloadProgress)
                                : "İndir"
                            tone: "tertiary"
                            enabled: !ZepicaBridge.modelDownloadActive
                            onClicked: ZepicaBridge.startModelDownload(modelData.modelId)
                        }

                        ZethropolButton {
                            objectName: "selectModel_" + modelData.modelId
                            text: isSelected ? "Seçili" : "Seç"
                            tone: isSelected ? "primary" : ""
                            enabled: !ZepicaBridge.busy
                            onClicked: ZepicaBridge.selectedModelId = modelData.modelId
                        }
                    }

                    // Separate Explicit Status Badges (never collapsed into a single Ready flag)
                    Flow {
                        Layout.fillWidth: true
                        spacing: ZepicaTheme.spacingXs

                        Repeater {
                            model: [
                                { label: "Catalogued", accent: false },
                                { label: hub.installLabel(modelData), accent: false },
                                { label: modelData.integrityVerified ? "Integrity Verified" : "Integrity Unverified", accent: false },
                                { label: hub.licenseLabel(modelData), accent: false },
                                { label: hub.commercialLabel(modelData), accent: false },
                                { label: hub.backendLabel(modelData), accent: false },
                                { label: hub.resourceLabel(modelData), accent: false },
                                { label: hub.executionPathLabel(modelData), accent: false },
                                { label: modelData.ready ? "Ready" : "Not Ready", accent: modelData.ready }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                implicitWidth: badgeTxt.implicitWidth + 14
                                implicitHeight: 22
                                radius: ZepicaTheme.radiusSm
                                color: modelData.accent ? ZepicaTheme.accentPrimary : ZepicaTheme.bgSurfaceSecondary
                                border.width: 1
                                border.color: modelData.accent ? ZepicaTheme.accentPrimary : ZepicaTheme.borderSubtle

                                Text {
                                    id: badgeTxt
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    textFormat: Text.PlainText
                                    color: modelData.accent ? ZepicaTheme.textOnChrome : ZepicaTheme.textSecondary
                                    font.pixelSize: 10
                                    font.bold: modelData.accent
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
