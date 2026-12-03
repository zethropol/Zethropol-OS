import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "anchaMainWindow"

    visible: true
    width: 1040
    height: 700
    minimumWidth: 800
    minimumHeight: 540
    title: "Zethropol ANCHA — Çoklu Model Orkestrasyon Konsolu"
    color: "#050818"

    property var workers: AnchaBridge.modelWorkers()

    Connections {
        target: AnchaBridge
        function onStateChanged() {
            root.workers = AnchaBridge.modelWorkers()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerRow.implicitHeight + 20
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            RowLayout {
                id: headerRow
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Rectangle {
                    width: 44
                    height: 44
                    radius: 11
                    color: "#050818"
                    border.width: 1
                    border.color: Qt.rgba(1, 1, 1, 0.35)
                    clip: true

                    Image {
                        anchors.fill: parent
                        anchors.margins: 2
                        source: "qrc:/icons/zethropol-ancha-256.png"
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: "ANCHA Çoklu Model Orkestrasyon Altyapısı"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: 19
                        font.bold: true
                    }
                    Text {
                        objectName: "anchaStatsLabel"
                        text: "Kuyrukta: " + AnchaBridge.queuedJobs
                              + "  •  Gerçek Tamamlanan: " + AnchaBridge.completedJobs
                              + "  •  Yedek/Mock: " + (AnchaBridge.degradedJobs + AnchaBridge.mockedJobs)
                              + "  •  Hatalı: " + AnchaBridge.failedJobs
                              + "  •  VRAM Bütçesi: " + AnchaBridge.totalVramMb + " MB"
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                    }
                }

                ZethropolButton {
                    objectName: "anchaRunQueueButton"
                    text: "Kuyruğu Çalıştır"
                    tone: "primary"
                    enabled: AnchaBridge.queuedJobs > 0
                    onClicked: AnchaBridge.runQueue()
                }
            }
        }

        // Model Registry Health Cards
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Repeater {
                model: root.workers
                delegate: Rectangle {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 92
                    radius: 12
                    color: "#0A1030"
                    border.width: 1
                    border.color: modelData.healthy ? "#1F3370" : "#FF4D8D"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 4

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: modelData.subsystem
                                color: "#00E5FF"
                                font.pixelSize: 13
                                font.bold: true
                            }
                            Rectangle {
                                width: 10; height: 10; radius: 5
                                color: modelData.healthy ? "#00E676" : "#FF4D8D"
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.displayName
                            textFormat: Text.PlainText
                            color: "#FFFFFF"
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "VRAM: " + modelData.vramMbRequired + " MB  •  " + (modelData.healthy ? "Sağlıklı" : "Devre Dışı")
                            textFormat: Text.PlainText
                            color: "#B8D8FF"
                            font.pixelSize: 10
                        }
                    }
                }
            }
        }

        // Creative Pipeline Launcher Bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: pipeRow.implicitHeight + 18
            radius: 12
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            RowLayout {
                id: pipeRow
                anchors.fill: parent
                anchors.margins: 10
                spacing: 10

                TextField {
                    id: pipelineThemeInput
                    objectName: "anchaPipelineInput"
                    Layout.fillWidth: true
                    placeholderText: "Çoklu model iş akışı teması girin (ZCI Konsept → ZETONE Beste + ZEPICA Kapak)..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    padding: 9
                    background: Rectangle {
                        radius: 8
                        color: "#050818"
                        border.width: 1
                        border.color: pipelineThemeInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }

                ZethropolButton {
                    objectName: "anchaStartPipelineButton"
                    text: "+ İş Akışı Oluştur"
                    tone: "primary"
                    enabled: pipelineThemeInput.text.trim().length > 0
                    onClicked: {
                        if (AnchaBridge.startCreativePipeline(pipelineThemeInput.text.trim(), "anatolian-synth", "anime")) {
                            pipelineThemeInput.text = ""
                        }
                    }
                }
            }
        }

        // Error banner
        Rectangle {
            visible: AnchaBridge.lastError.length > 0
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
                text: AnchaBridge.lastError
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
        }

        // Jobs Queue & History
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"
            clip: true

            ListView {
                id: jobsListView
                objectName: "anchaJobsListView"
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                clip: true
                model: AnchaBridge

                delegate: Rectangle {
                    required property string jobId
                    required property string pipelineId
                    required property int stepIndex
                    required property string subsystem
                    required property string schema
                    required property string priorityLabel
                    required property string status
                    required property string statusLabel
                    required property string errorMessage
                    required property string executionBackend
                    required property string executionModeLabel
                    required property string usedModel
                    required property bool fallbackUsed
                    required property string fallbackReason
                    required property string artifactPaths

                    readonly property bool isDegradedOrMock: status === "mocked" || status === "completed_degraded" || fallbackUsed
                    readonly property string detailText: fallbackReason.length > 0
                        ? ("Fallback: " + fallbackReason)
                        : (errorMessage.length > 0
                            ? errorMessage
                            : (artifactPaths.length > 0
                                ? ("Çıktı: " + artifactPaths)
                                : ("İş ID: " + jobId.substring(0, 8) + "  •  Öncelik: " + priorityLabel)))

                    width: jobsListView.width
                    implicitHeight: 74
                    radius: 10
                    color: "#070C24"
                    border.width: 1
                    border.color: status === "completed" ? "#00E5FF"
                                : (isDegradedOrMock ? "#FFB300"
                                : (status === "failed" ? "#FF4D8D" : "#1F3370"))

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 10

                        Rectangle {
                            radius: 6
                            color: "#112457"
                            border.width: 1
                            border.color: "#2979FF"
                            implicitWidth: 74
                            implicitHeight: 24
                            Text {
                                anchors.centerIn: parent
                                text: subsystem
                                color: "#FFFFFF"
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                Layout.fillWidth: true
                                text: (pipelineId.length > 0 ? ("[" + pipelineId + " #" + stepIndex + "] ") : "") + schema
                                textFormat: Text.PlainText
                                color: "#FFFFFF"
                                font.pixelSize: 12
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: "Yürütme: " + executionModeLabel
                                      + (executionBackend.length > 0 ? (" [" + executionBackend + "]") : "")
                                      + (usedModel.length > 0 ? ("  •  Model: " + usedModel) : "")
                                textFormat: Text.PlainText
                                color: isDegradedOrMock ? "#FFD54F" : "#7CE8FF"
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: detailText
                                textFormat: Text.PlainText
                                color: status === "failed" ? "#FF6B9D" : (isDegradedOrMock ? "#FFB74D" : "#B8D8FF")
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }
                        }

                        Rectangle {
                            radius: 6
                            color: status === "completed" ? "#0B2942"
                                 : (isDegradedOrMock ? "#3B2A06"
                                 : (status === "failed" ? "#361233" : "#1B164F"))
                            border.width: 1
                            border.color: status === "completed" ? "#00E5FF"
                                        : (isDegradedOrMock ? "#FFB300"
                                        : (status === "failed" ? "#FF4D8D" : "#7C4DFF"))
                            implicitWidth: statusTxt.implicitWidth + 14
                            implicitHeight: 24
                            Text {
                                id: statusTxt
                                anchors.centerIn: parent
                                text: statusLabel
                                color: "#FFFFFF"
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                visible: AnchaBridge.totalJobs === 0
                text: "Kuyrukta iş yok. Yukarıdan çoklu model iş akışı başlatın."
                color: "#B8D8FF"
                font.pixelSize: 13
            }
        }
    }
}
