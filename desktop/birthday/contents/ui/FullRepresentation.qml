import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.zethropol.birthday 1.0

Item {
    id: fullRoot

    required property var store
    property string fontSizeMode: "medium" // small | medium | large
    property int cellScalePercent: 100
    property bool weekStartsMonday: true
    property bool showYearInHeader: true
    property int cardOpacity: 92

    readonly property real effectiveOpacity: Math.max(0.15, Math.min(1.0, cardOpacity / 100.0))

    property int viewYear: new Date().getFullYear()
    property int viewMonth: new Date().getMonth() + 1 // 1..12
    property int selectedDay: new Date().getDate()
    property bool showForm: false
    property string editingId: ""
    property string pendingDeleteId: ""

    // Reactive revision counter bumped whenever store records or colors change
    property int dataRevision: 0

    readonly property int baseFontPx: fontSizeMode === "small" ? 10 : (fontSizeMode === "large" ? 14 : 12)
    readonly property real scaleFactor: Math.max(0.8, Math.min(1.3, cellScalePercent / 100.0))

    readonly property var monthCells: {
        void(fullRoot.dataRevision)
        return store ? store.buildMonthGrid(viewYear, viewMonth, weekStartsMonday) : []
    }
    readonly property var selectedDayEntries: {
        void(fullRoot.dataRevision)
        if (!store || selectedDay < 1) return []
        var list = store.birthdaysOn(viewMonth, selectedDay)
        // Non-leap year Feb 28 also surfaces Feb 29 birthdays
        var isLeap = (viewYear % 4 === 0 && (viewYear % 100 !== 0 || viewYear % 400 === 0))
        if (!isLeap && viewMonth === 2 && selectedDay === 28) {
            var feb29 = store.birthdaysOn(2, 29)
            for (var i = 0; i < feb29.length; ++i) list.push(feb29[i])
        }
        return list
    }

    Connections {
        target: fullRoot.store
        function onRecordsChanged() { fullRoot.dataRevision += 1 }
        function onColorsChanged() { fullRoot.dataRevision += 1 }
    }

    function prevMonth() {
        if (viewMonth === 1) { viewMonth = 12; viewYear -= 1 }
        else { viewMonth -= 1 }
        selectedDay = 0
        pendingDeleteId = ""
    }

    function nextMonth() {
        if (viewMonth === 12) { viewMonth = 1; viewYear += 1 }
        else { viewMonth += 1 }
        selectedDay = 0
        pendingDeleteId = ""
    }

    function openAddForm() {
        editingId = ""
        formFirstName.text = ""
        formLastName.text = ""
        formDay.value = selectedDay > 0 ? selectedDay : 1
        formMonth.value = viewMonth
        formCategory.currentIndex = 0
        showForm = true
    }

    function openEditForm(rec) {
        editingId = rec.id
        formFirstName.text = rec.firstName
        formLastName.text = rec.lastName
        formDay.value = rec.day
        formMonth.value = rec.month
        formCategory.currentIndex = rec.category === "family" ? 0 : (rec.category === "friend" ? 1 : 2)
        showForm = true
    }

    implicitWidth: 340
    implicitHeight: 370
    Layout.minimumWidth: 250
    Layout.minimumHeight: 280
    Layout.preferredWidth: 340
    Layout.preferredHeight: 370

    // Theme-aware Plasma 6 Surface (adapts automatically to Neon Navy, Amber Night, etc.)
    Rectangle {
        id: surface
        objectName: "birthdaySurface"
        anchors.fill: parent
        radius: 16
        color: Qt.rgba(Kirigami.Theme.backgroundColor.r, Kirigami.Theme.backgroundColor.g, Kirigami.Theme.backgroundColor.b, fullRoot.effectiveOpacity)
        border.width: 1
        border.color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, Math.max(0.42, fullRoot.effectiveOpacity * 0.72))
        clip: true
        layer.enabled: true
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowBlur: 0.68
            shadowVerticalOffset: 4
            shadowColor: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.28)
        }

        Rectangle {
            anchors.fill: parent
            radius: surface.radius
            opacity: fullRoot.effectiveOpacity
            gradient: Gradient {
                GradientStop { position: 0.0; color: Kirigami.Theme.alternateBackgroundColor }
                GradientStop { position: 1.0; color: Kirigami.Theme.backgroundColor }
            }
        }

        ColumnLayout {
            anchors { fill: parent; margins: 12 }
            spacing: 8

            // 1. Header: Prev | Month Title | Next | Add (+)
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Controls.ToolButton {
                    objectName: "prevMonthButton"
                    text: "<"
                    implicitWidth: 26
                    implicitHeight: 26
                    onClicked: fullRoot.prevMonth()
                    contentItem: Controls.Label { text: parent.text; color: Kirigami.Theme.highlightColor; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 7; color: Kirigami.Theme.alternateBackgroundColor; border.width: 1; border.color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.45) }
                }

                Controls.Label {
                    objectName: "monthTitleLabel"
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: (fullRoot.store ? fullRoot.store.monthNameTr(fullRoot.viewMonth) : "")
                          + (fullRoot.showYearInHeader ? (" " + fullRoot.viewYear) : "")
                    color: Kirigami.Theme.textColor
                    font.pixelSize: fullRoot.baseFontPx + 2
                    font.bold: true
                    elide: Text.ElideRight
                }

                Controls.ToolButton {
                    objectName: "nextMonthButton"
                    text: ">"
                    implicitWidth: 26
                    implicitHeight: 26
                    onClicked: fullRoot.nextMonth()
                    contentItem: Controls.Label { text: parent.text; color: Kirigami.Theme.highlightColor; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 7; color: Kirigami.Theme.alternateBackgroundColor; border.width: 1; border.color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.45) }
                }

                Controls.ToolButton {
                    objectName: "addBirthdayButton"
                    text: "+"
                    implicitWidth: 26
                    implicitHeight: 26
                    onClicked: fullRoot.openAddForm()
                    contentItem: Controls.Label { text: parent.text; color: Kirigami.Theme.highlightedTextColor; font.pixelSize: 15; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 7; color: Kirigami.Theme.highlightColor; border.width: 1; border.color: Qt.lighter(Kirigami.Theme.highlightColor, 1.25) }
                }
            }

            // 2. Weekday Headers (Turkish)
            GridLayout {
                Layout.fillWidth: true
                columns: 7
                columnSpacing: 3

                Repeater {
                    model: fullRoot.store ? fullRoot.store.weekdayLabelsTr(fullRoot.weekStartsMonday) : []
                    delegate: Controls.Label {
                        required property string modelData
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: modelData
                        color: Kirigami.Theme.disabledTextColor
                        font.pixelSize: Math.max(9, fullRoot.baseFontPx - 2)
                        font.bold: true
                    }
                }
            }

            // 3. Adaptive Monthly Calendar Grid
            GridLayout {
                objectName: "calendarGrid"
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: 7
                columnSpacing: 3
                rowSpacing: 3

                Repeater {
                    model: fullRoot.monthCells
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool inMonth: Boolean(modelData.inCurrentMonth)
                        readonly property bool hasBday: Number(modelData.count || 0) > 0
                        readonly property bool isSel: inMonth && Number(modelData.day) === fullRoot.selectedDay

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: Math.round(24 * fullRoot.scaleFactor)
                        radius: 7
                        color: !inMonth ? "transparent"
                             : isSel    ? Qt.rgba(41 / 255, 121 / 255, 255 / 255, 0.35)
                             : hasBday  ? Qt.rgba(17 / 255, 29 / 255, 62 / 255, 0.92)
                                        : Qt.rgba(11 / 255, 19 / 255, 43 / 255, 0.55)
                        border.width: isSel ? 1.5 : (modelData.isToday ? 1.2 : (hasBday ? 1 : 0))
                        border.color: isSel ? Kirigami.Theme.highlightColor
                                    : modelData.isToday ? Kirigami.Theme.highlightColor
                                    : hasBday ? modelData.markerColor : "transparent"

                        Column {
                            anchors.centerIn: parent
                            spacing: 2
                            visible: inMonth

                            Controls.Label {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: String(modelData.day)
                                color: modelData.isToday ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                                font.pixelSize: fullRoot.baseFontPx
                                font.bold: Boolean(modelData.isToday || hasBday)
                            }

                            // Single marker dot (category color for 1 person, fixed shared color for 2+)
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                visible: hasBday
                                width: Math.round(6 * fullRoot.scaleFactor)
                                height: Math.round(6 * fullRoot.scaleFactor)
                                radius: width * 0.5
                                color: modelData.markerColor || Kirigami.Theme.highlightColor
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            enabled: inMonth
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                fullRoot.selectedDay = Number(modelData.day)
                                fullRoot.pendingDeleteId = ""
                            }
                        }
                    }
                }
            }

            // 4. Selected Day Birthdays Band (with Edit & Delete confirmation)
            Rectangle {
                objectName: "selectedDayPanel"
                Layout.fillWidth: true
                implicitHeight: dayListCol.implicitHeight + 12
                radius: 10
                color: Qt.rgba(17 / 255, 29 / 255, 62 / 255, 0.85)
                border.width: 1
                border.color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.45)

                ColumnLayout {
                    id: dayListCol
                    anchors { fill: parent; margins: 6 }
                    spacing: 4

                    Controls.Label {
                        Layout.fillWidth: true
                        text: fullRoot.selectedDay > 0
                            ? (fullRoot.selectedDay + " " + (fullRoot.store ? fullRoot.store.monthNameTr(fullRoot.viewMonth) : "")
                               + (fullRoot.selectedDayEntries.length > 0
                                  ? (" • " + fullRoot.selectedDayEntries.length + " doğum günü")
                                  : " • Kayıt yok"))
                            : "Ayrıntı için bir güne dokunun"
                        color: Kirigami.Theme.highlightColor
                        font.pixelSize: Math.max(9, fullRoot.baseFontPx - 2)
                        font.bold: true
                        elide: Text.ElideRight
                    }

                    Repeater {
                        model: fullRoot.selectedDayEntries
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 4

                            Controls.Label {
                                Layout.fillWidth: true
                                text: modelData.fullName + " (" + modelData.categoryLabel + ")"
                                color: Kirigami.Theme.textColor
                                font.pixelSize: Math.max(9, fullRoot.baseFontPx - 1)
                                elide: Text.ElideRight
                            }

                            Controls.ToolButton {
                                visible: fullRoot.pendingDeleteId !== modelData.id
                                text: "Düzenle"
                                implicitHeight: 20
                                onClicked: fullRoot.openEditForm(modelData)
                                contentItem: Controls.Label { text: parent.text; color: Kirigami.Theme.disabledTextColor; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: Qt.rgba(41 / 255, 121 / 255, 255 / 255, 0.25) }
                            }

                            Controls.ToolButton {
                                visible: fullRoot.pendingDeleteId !== modelData.id
                                text: "Sil"
                                implicitHeight: 20
                                onClicked: fullRoot.pendingDeleteId = modelData.id
                                contentItem: Controls.Label { text: parent.text; color: "#FF8A80"; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: Qt.rgba(255 / 255, 82 / 255, 82 / 255, 0.20) }
                            }

                            Controls.ToolButton {
                                visible: fullRoot.pendingDeleteId === modelData.id
                                text: "Onayla"
                                implicitHeight: 20
                                onClicked: {
                                    fullRoot.store.removeBirthday(modelData.id)
                                    fullRoot.pendingDeleteId = ""
                                }
                                contentItem: Controls.Label { text: parent.text; color: Kirigami.Theme.textColor; font.pixelSize: 9; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: "#D32F2F" }
                            }

                            Controls.ToolButton {
                                visible: fullRoot.pendingDeleteId === modelData.id
                                text: "İptal"
                                implicitHeight: 20
                                onClicked: fullRoot.pendingDeleteId = ""
                                contentItem: Controls.Label { text: parent.text; color: Kirigami.Theme.disabledTextColor; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.45) }
                            }
                        }
                    }
                }
            }
        }

        // 5. Inline Add / Edit Modal Overlay
        Rectangle {
            objectName: "birthdayFormOverlay"
            visible: fullRoot.showForm
            anchors.fill: parent
            radius: surface.radius
            color: Qt.rgba(5 / 255, 10 / 255, 24 / 255, 0.94)

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width - 24, 300)
                spacing: 8

                Controls.Label {
                    text: fullRoot.editingId.length > 0 ? "Kaydı Düzenle" : "Yeni Doğum Günü"
                    color: Kirigami.Theme.highlightColor
                    font.pixelSize: 13
                    font.bold: true
                }

                Controls.TextField {
                    id: formFirstName
                    objectName: "formFirstName"
                    Layout.fillWidth: true
                    placeholderText: "Ad"
                }

                Controls.TextField {
                    id: formLastName
                    objectName: "formLastName"
                    Layout.fillWidth: true
                    placeholderText: "Soyad"
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Controls.Label { text: "Gün:"; color: Kirigami.Theme.disabledTextColor; font.pixelSize: 11 }
                    Controls.SpinBox { id: formDay; from: 1; to: 31; value: 1; Layout.fillWidth: true }
                    Controls.Label { text: "Ay:"; color: Kirigami.Theme.disabledTextColor; font.pixelSize: 11 }
                    Controls.SpinBox { id: formMonth; from: 1; to: 12; value: 1; Layout.fillWidth: true }
                }

                Controls.ComboBox {
                    id: formCategory
                    Layout.fillWidth: true
                    model: [
                        { text: "Aile (Turkuaz)", value: "family" },
                        { text: "Yakın Arkadaş (Mor)", value: "friend" },
                        { text: "Diğer (Yeşil)", value: "other" }
                    ]
                    textRole: "text"
                }

                Controls.Label {
                    visible: Boolean(fullRoot.store && fullRoot.store.lastError.length > 0)
                    text: fullRoot.store ? fullRoot.store.lastError : ""
                    color: "#FF5252"
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Controls.Button {
                        text: "İptal"
                        Layout.fillWidth: true
                        onClicked: fullRoot.showForm = false
                    }

                    Controls.Button {
                        objectName: "formSaveButton"
                        text: "Kaydet"
                        Layout.fillWidth: true
                        onClicked: {
                            var cat = formCategory.model[formCategory.currentIndex].value
                            var ok = false
                            if (fullRoot.editingId.length > 0) {
                                ok = fullRoot.store.updateBirthday(
                                    fullRoot.editingId, formFirstName.text, formLastName.text,
                                    formDay.value, formMonth.value, cat)
                            } else {
                                ok = fullRoot.store.addBirthday(
                                    formFirstName.text, formLastName.text,
                                    formDay.value, formMonth.value, cat) !== ""
                            }
                            if (ok) {
                                fullRoot.viewMonth = formMonth.value
                                fullRoot.selectedDay = formDay.value
                                fullRoot.showForm = false
                            }
                        }
                    }
                }
            }
        }
    }
}
