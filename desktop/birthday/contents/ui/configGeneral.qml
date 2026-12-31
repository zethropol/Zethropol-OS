import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.zethropol.birthday 1.0

Item {
    id: cfgRoot

    property string cfg_fontSizeMode: "medium"
    property int cfg_cellScalePercent: 100
    property bool cfg_weekStartsMonday: true
    property bool cfg_showYearInHeader: true
    property string cfg_familyColor: "#00E5FF"
    property string cfg_friendColor: "#8055D9"
    property string cfg_otherColor: "#2ED573"
    property int cfg_cardOpacity: 92
    property bool cfg_notificationsEnabled: true

    BirthdayStore {
        id: cfgStore
    }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: mainCol.implicitHeight + 16
        clip: true

        ColumnLayout {
            id: mainCol
            width: parent.width - 16
            x: 8
            y: 8
            spacing: 12

            // 1. Görünüm
            Controls.GroupBox {
                title: "Görünüm"
                Layout.fillWidth: true

                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 10
                    rowSpacing: 8

                    Controls.Label { text: "Yazı boyutu:" }
                    Controls.ComboBox {
                        objectName: "configFontSizeCombo"
                        model: [
                            { text: "Küçük", value: "small" },
                            { text: "Orta", value: "medium" },
                            { text: "Büyük", value: "large" }
                        ]
                        textRole: "text"
                        currentIndex: cfgRoot.cfg_fontSizeMode === "small" ? 0
                                    : (cfgRoot.cfg_fontSizeMode === "large" ? 2 : 1)
                        onActivated: function(idx) {
                            cfgRoot.cfg_fontSizeMode = model[idx].value
                        }
                    }

                    Controls.Label { text: "Hücre ölçeği (%" + cfgRoot.cfg_cellScalePercent + "):" }
                    Controls.Slider {
                        objectName: "configCellScaleSlider"
                        Layout.fillWidth: true
                        from: 80
                        to: 130
                        stepSize: 5
                        value: cfgRoot.cfg_cellScalePercent
                        onMoved: cfgRoot.cfg_cellScalePercent = Math.round(value)
                    }

                    Controls.Label { text: "Aile rengi:" }
                    Controls.TextField {
                        text: cfgRoot.cfg_familyColor
                        onEditingFinished: cfgRoot.cfg_familyColor = text.trim()
                    }

                    Controls.Label { text: "Yakın Arkadaş rengi:" }
                    Controls.TextField {
                        text: cfgRoot.cfg_friendColor
                        onEditingFinished: cfgRoot.cfg_friendColor = text.trim()
                    }

                    Controls.Label { text: "Diğer rengi:" }
                    Controls.TextField {
                        text: cfgRoot.cfg_otherColor
                        onEditingFinished: cfgRoot.cfg_otherColor = text.trim()
                    }

                    Controls.Label { text: "Kart opaklığı (%" + cfgRoot.cfg_cardOpacity + "):" }
                    Controls.Slider {
                        objectName: "configCardOpacitySlider"
                        Layout.fillWidth: true
                        from: 15
                        to: 100
                        stepSize: 5
                        value: cfgRoot.cfg_cardOpacity
                        onMoved: cfgRoot.cfg_cardOpacity = Math.round(value)
                    }
                }
            }

            // 2. Takvim
            Controls.GroupBox {
                title: "Takvim"
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 6

                    Controls.CheckBox {
                        objectName: "configWeekStartCheck"
                        text: "Hafta Pazartesi ile başlasın (kapalıysa Pazar)"
                        checked: cfgRoot.cfg_weekStartsMonday
                        onToggled: cfgRoot.cfg_weekStartsMonday = checked
                    }

                    Controls.CheckBox {
                        objectName: "configShowYearCheck"
                        text: "Ay başlığında yılı göster"
                        checked: cfgRoot.cfg_showYearInHeader
                        onToggled: cfgRoot.cfg_showYearInHeader = checked
                    }

                    Controls.CheckBox {
                        objectName: "configNotificationsCheck"
                        text: "Bugünkü doğum günleri için masaüstü bildirimi gönder"
                        checked: cfgRoot.cfg_notificationsEnabled
                        onToggled: cfgRoot.cfg_notificationsEnabled = checked
                    }
                }
            }

            // 3. Kayıtlar
            Controls.GroupBox {
                title: "Kayıtlar (" + cfgStore.recordCount + ")"
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Controls.TextField { id: addFn; placeholderText: "Ad"; Layout.fillWidth: true }
                        Controls.TextField { id: addLn; placeholderText: "Soyad"; Layout.fillWidth: true }
                        Controls.SpinBox { id: addDay; from: 1; to: 31; value: 1 }
                        Controls.SpinBox { id: addMonth; from: 1; to: 12; value: 1 }
                        Controls.Button {
                            text: "Ekle"
                            onClicked: {
                                if (cfgStore.addBirthday(addFn.text, addLn.text, addDay.value, addMonth.value, "family") !== "") {
                                    addFn.text = ""
                                    addLn.text = ""
                                }
                            }
                        }
                    }

                    Controls.Label {
                        visible: cfgStore.lastError.length > 0
                        text: cfgStore.lastError
                        color: "#FF5252"
                        font.pixelSize: 11
                    }

                    Repeater {
                        model: cfgStore.records
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Controls.Label {
                                Layout.fillWidth: true
                                text: modelData.fullName + " (" + modelData.day + " " + BirthdayStore.monthNameTr(modelData.month) + " • " + modelData.categoryLabel + ")"
                                color: Kirigami.Theme.textColor
                                elide: Text.ElideRight
                            }
                            Controls.Button {
                                text: "Sil"
                                onClicked: cfgStore.removeBirthday(modelData.id)
                            }
                        }
                    }
                }
            }
        }
    }
}
