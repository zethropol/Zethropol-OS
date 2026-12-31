import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "readSpaceMainWindow"
    visible: true
    width: 1140
    height: 770
    minimumWidth: 880
    minimumHeight: 620
    title: "Zethropol ReadSpace — Okuma ve Kitap Keşif Merkezi"
    color: "#080D1B"

    readonly property color bgCanvas: "#080D1B"
    readonly property color bgCard: "#11182D"
    readonly property color bgCardAlt: "#17223E"
    readonly property color borderSubtle: "#253459"
    readonly property color textPrimary: "#F1F5F9"
    readonly property color textSecondary: "#94A3B8"
    readonly property color accentCyan: "#38BDF8"
    readonly property color accentViolet: "#A855F7"
    readonly property color accentGold: "#FBBF24"
    readonly property color accentEmerald: "#22C55E"
    readonly property color accentDanger: "#EF4444"

    property int activeTab: 0
    property string targetBookId: ""
    property string targetBookTitle: ""
    property string editingBookId: ""

    readonly property var genreChoices: ["Bilim Kurgu", "Distopya", "Fantastik", "Türk Edebiyatı", "Klasik", "Felsefe", "Psikoloji", "Tarih", "Polisiye", "Bilim", "Kişisel Gelişim", "Genel"]
    readonly property var statusCodes: ["reading", "want", "finished", "abandoned"]
    readonly property var statusLabels: ["Okunuyor", "Okunacak", "Tamamlandı", "Yarım Bırakıldı"]
    property var selectedThemeTags: []
    property string targetQuoteId: ""

    function hasThemeTag(tag) {
        return selectedThemeTags.indexOf(tag) >= 0
    }

    function toggleThemeTag(tag) {
        var copy = selectedThemeTags.slice()
        var idx = copy.indexOf(tag)
        if (idx >= 0) {
            copy.splice(idx, 1)
        } else {
            copy.push(tag)
        }
        selectedThemeTags = copy
    }

    function openAddBookDialog() {
        editingBookId = ""
        abTitle.text = ""
        abAuthor.text = ""
        abGenre.currentIndex = 0
        abPages.text = "300"
        abCurrentPage.text = "0"
        abStatus.currentIndex = 1 // Okunacak
        abSeries.text = ""
        abSeriesOrd.text = "0"
        abShelf.text = ""
        selectedThemeTags = []
        addBookDialog.open()
    }

    function openEditBookDialog(book) {
        editingBookId = book.id || ""
        abTitle.text = book.title || ""
        abAuthor.text = book.author || ""
        const gIdx = genreChoices.indexOf(book.genre || "")
        abGenre.currentIndex = gIdx >= 0 ? gIdx : (genreChoices.length - 1)
        abPages.text = String(book.totalPages || 300)
        abCurrentPage.text = String(book.currentPage || 0)
        const sIdx = statusCodes.indexOf(book.status || "want")
        abStatus.currentIndex = sIdx >= 0 ? sIdx : 1
        abSeries.text = book.seriesName || ""
        abSeriesOrd.text = String(book.seriesOrder || 0)
        abShelf.text = book.shelfName || ""
        var rawTags = (book.tags || "").split(",")
        var parsed = []
        for (var i = 0; i < rawTags.length; ++i) {
            var t = rawTags[i].trim()
            if (t.length > 0 && parsed.indexOf(t) < 0) parsed.push(t)
        }
        selectedThemeTags = parsed
        addBookDialog.open()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Header & Navigation
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight + 20
            color: "#0D1428"
            border.width: 1
            border.color: root.borderSubtle

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Image {
                        source: "qrc:/icons/zethropol-read-space.png"
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        Text {
                            text: "Zethropol ReadSpace"
                            color: root.textPrimary
                            font.pixelSize: 18
                            font.bold: true
                        }
                        Text {
                            text: "Kitaplık: " + ReadSpace.stats.totalBooks
                                  + " • Okunuyor: " + ReadSpace.stats.readingCount
                                  + " • Ödünç: " + ReadSpace.stats.loanedCount
                                  + " • Seri: " + ReadSpace.stats.streakDays + " gün"
                                  + (ReadSpace.statusMessage.length > 0 ? (" • " + ReadSpace.statusMessage) : "")
                            color: root.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    Button {
                        text: "+ Kitap Ekle"
                        onClicked: root.openAddBookDialog()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { title: "Okuma Masası", idx: 0 },
                            { title: "Kitaplık & Ödünç", idx: 1 },
                            { title: "Alıntılar & Yorumlar", idx: 2 },
                            { title: "Keşif & DNA", idx: 3 },
                            { title: "İstatistikler", idx: 4 }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool selected: root.activeTab === modelData.idx
                            Layout.fillWidth: true
                            implicitHeight: 34
                            radius: 8
                            color: selected ? root.accentCyan : root.bgCardAlt
                            border.width: 1
                            border.color: selected ? root.accentCyan : root.borderSubtle

                            Text {
                                anchors.centerIn: parent
                                text: modelData.title
                                color: selected ? "#080D1B" : root.textPrimary
                                font.pixelSize: 12
                                font.bold: selected
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.activeTab = modelData.idx
                            }
                        }
                    }
                }
            }
        }

        // Main Stack
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.activeTab

            // TAB 0: Reading Desk, Goals & Stopwatch
            ScrollView {
                id: deskScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    id: readingDeskColumn
                    objectName: "readingDeskColumn"
                    width: deskScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    // Goals & Session Bar
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: goalCol.implicitHeight + 20
                            radius: 12
                            color: root.bgCard
                            border.width: 1
                            border.color: root.accentViolet

                            ColumnLayout {
                                id: goalCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: "Yıllık Okuma Hedefi: " + ReadSpace.stats.finishedThisYear + " / " + ReadSpace.yearlyGoal + " kitap"
                                        color: root.textPrimary
                                        font.pixelSize: 13
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Button { text: "−"; onClicked: ReadSpace.yearlyGoal = ReadSpace.yearlyGoal - 1 }
                                    Button { text: "+"; onClicked: ReadSpace.yearlyGoal = ReadSpace.yearlyGoal + 1 }
                                }
                                ProgressBar {
                                    Layout.fillWidth: true
                                    from: 0; to: 1
                                    value: ReadSpace.stats.yearlyGoalProgress
                                }
                                Text {
                                    text: "Bugün: " + ReadSpace.stats.todayPages + " / " + ReadSpace.dailyPageGoal + " sayfa • Okuma Serisi: " + ReadSpace.stats.streakDays + " gün"
                                    color: root.accentCyan
                                    font.pixelSize: 11
                                }
                            }
                        }

                        // Active Reading Session Stopwatch
                        Rectangle {
                            visible: ReadSpace.sessionBookId.length > 0
                            Layout.preferredWidth: 320
                            implicitHeight: sessCol.implicitHeight + 20
                            radius: 12
                            color: root.bgCardAlt
                            border.width: 1
                            border.color: root.accentCyan

                            ColumnLayout {
                                id: sessCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 6

                                Text {
                                    text: "Canlı Okuma Oturumu: " + ReadSpace.sessionElapsedText
                                    color: root.accentCyan
                                    font.pixelSize: 14
                                    font.bold: true
                                }
                                RowLayout {
                                    spacing: 6
                                    Button {
                                        text: ReadSpace.sessionRunning ? "Duraklat" : "Devam"
                                        onClicked: ReadSpace.toggleSessionPause()
                                    }
                                    Button {
                                        text: "Oturumu Bitir"
                                        onClicked: {
                                            sessionPagesField.text = "20"
                                            finishSessionDialog.open()
                                        }
                                    }
                                    Button {
                                        text: "İptal"
                                        onClicked: ReadSpace.cancelSession()
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "Şu An Okunanlar"
                            color: root.textPrimary
                            font.pixelSize: 15
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        Button {
                            text: "Keşif & Öneriler →"
                            onClicked: root.activeTab = 3
                        }
                    }

                    Rectangle {
                        visible: ReadSpace.readingBooks.length === 0
                        Layout.fillWidth: true
                        implicitHeight: 84
                        radius: 10
                        color: root.bgCard
                        border.width: 1
                        border.color: root.borderSubtle

                        Text {
                            anchors.centerIn: parent
                            text: "Şu an okunan kitap yok. '+ Kitap Ekle' veya 'Keşif & DNA' sekmesinden yeni bir kitaba başlayabilirsin."
                            color: root.textSecondary
                            font.pixelSize: 12
                        }
                    }

                    Repeater {
                        model: ReadSpace.readingBooks
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: rbCol.implicitHeight + 24
                            radius: 12
                            color: root.bgCard
                            border.width: 1
                            border.color: root.borderSubtle

                            ColumnLayout {
                                id: rbCol
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Text {
                                        text: modelData.title
                                        color: root.textPrimary
                                        font.pixelSize: 15
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: modelData.author + " • " + modelData.genre
                                        color: root.accentViolet
                                        font.pixelSize: 12
                                    }
                                    Text {
                                        text: "%" + modelData.progressPct
                                        color: root.accentCyan
                                        font.pixelSize: 13
                                        font.bold: true
                                    }
                                }

                                ProgressBar {
                                    Layout.fillWidth: true
                                    from: 0; to: 1
                                    value: modelData.progress
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Text {
                                        text: "Sayfa: " + modelData.currentPage + " / " + modelData.totalPages + " (Kalan: " + modelData.remainingPages + ")"
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                        Layout.fillWidth: true
                                    }
                                    Button { text: "+10 s."; onClicked: ReadSpace.advancePages(modelData.id, 10) }
                                    Button { text: "+25 s."; onClicked: ReadSpace.advancePages(modelData.id, 25) }
                                    Button { text: "+50 s."; onClicked: ReadSpace.advancePages(modelData.id, 50) }
                                    Button {
                                        text: "Kronometre"
                                        enabled: ReadSpace.sessionBookId.length === 0
                                        onClicked: ReadSpace.startSession(modelData.id)
                                    }
                                    Button {
                                        text: "Alıntı Ekle"
                                        onClicked: {
                                            root.targetBookId = modelData.id
                                            root.targetBookTitle = modelData.title
                                            qPageField.text = String(modelData.currentPage)
                                            qTextField.text = ""
                                            qTagsField.text = ""
                                            addQuoteDialog.open()
                                        }
                                    }
                                    Button {
                                        text: "Düzenle"
                                        onClicked: root.openEditBookDialog(modelData)
                                    }
                                    Button {
                                        text: "Değerlendir"
                                        onClicked: {
                                            root.targetBookId = modelData.id
                                            root.targetBookTitle = modelData.title
                                            revTextField.text = modelData.reviewText
                                            reviewDialog.open()
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 1: Library, Series & Loan Tracking
            ScrollView {
                id: libScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: libScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    // Filter Bar
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: lfCol.implicitHeight + 18
                        radius: 10
                        color: root.bgCard
                        border.width: 1
                        border.color: root.borderSubtle

                        ColumnLayout {
                            id: lfCol
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                TextField {
                                    Layout.fillWidth: true
                                    placeholderText: "Kitaplıkta ara (başlık, yazar, seri, raf, etiket)..."
                                    onTextChanged: ReadSpace.librarySearchQuery = text
                                }
                                Button {
                                    text: "+ Elle Kitap Ekle"
                                    onClicked: root.openAddBookDialog()
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Repeater {
                                    model: ["Tümü", "Okunuyor", "Okunacak", "Tamamlandı", "Yarım Bırakıldı", "Favoriler", "Ödünç Verilenler"]
                                    delegate: Button {
                                        required property string modelData
                                        text: modelData
                                        highlighted: ReadSpace.libraryStatusFilter === modelData
                                        onClicked: ReadSpace.libraryStatusFilter = modelData
                                    }
                                }
                            }
                        }
                    }

                    // Active Loans Highlight Box
                    Rectangle {
                        visible: ReadSpace.loanedBooks.length > 0
                        Layout.fillWidth: true
                        implicitHeight: loanCol.implicitHeight + 20
                        radius: 10
                        color: root.bgCard
                        border.width: 1
                        border.color: root.accentGold

                        ColumnLayout {
                            id: loanCol
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6

                            Text {
                                text: "Ödünç Verilen Kitaplar (" + ReadSpace.loanedBooks.length + ")"
                                color: root.accentGold
                                font.pixelSize: 13
                                font.bold: true
                            }

                            Repeater {
                                model: ReadSpace.loanedBooks
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Text {
                                        text: "• " + modelData.title + " → " + modelData.loanedTo + " (" + modelData.loanedAtText + ", " + modelData.loanedDays + " gündür)" + (modelData.loanNote.length > 0 ? (" — " + modelData.loanNote) : "")
                                        color: root.textPrimary
                                        font.pixelSize: 12
                                        Layout.fillWidth: true
                                    }
                                    Button {
                                        text: "Teslim Alındı"
                                        onClicked: ReadSpace.returnBook(modelData.id)
                                    }
                                }
                            }
                        }
                    }

                    // Series Tracker
                    Rectangle {
                        visible: ReadSpace.seriesGroups.length > 0
                        Layout.fillWidth: true
                        implicitHeight: serCol.implicitHeight + 20
                        radius: 10
                        color: root.bgCard
                        border.width: 1
                        border.color: root.accentViolet

                        ColumnLayout {
                            id: serCol
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6

                            Text {
                                text: "Kitap Serileri (" + ReadSpace.seriesGroups.length + ")"
                                color: root.accentViolet
                                font.pixelSize: 13
                                font.bold: true
                            }

                            Repeater {
                                model: ReadSpace.seriesGroups
                                delegate: ColumnLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 3
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text {
                                            text: modelData.seriesName + " (" + modelData.finishedCount + "/" + modelData.totalCount + " okundu)"
                                            color: root.textPrimary
                                            font.pixelSize: 12
                                            font.bold: true
                                            Layout.fillWidth: true
                                        }
                                        Text {
                                            text: "Sıradaki: " + modelData.nextBook
                                            color: root.accentCyan
                                            font.pixelSize: 11
                                        }
                                    }
                                    ProgressBar { Layout.fillWidth: true; from: 0; to: 1; value: modelData.progress }
                                    Text {
                                        text: modelData.booksSummary
                                        color: root.textSecondary
                                        font.pixelSize: 10
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                            }
                        }
                    }

                    // Library Book Cards
                    Repeater {
                        model: ReadSpace.libraryBooks
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: lbCol.implicitHeight + 20
                            radius: 10
                            color: root.bgCard
                            border.width: 1
                            border.color: modelData.loaned ? root.accentGold : root.borderSubtle

                            ColumnLayout {
                                id: lbCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Rectangle {
                                        Layout.preferredWidth: 44
                                        Layout.preferredHeight: 64
                                        radius: 6
                                        color: "#0C1528"
                                        border.width: 1
                                        border.color: root.borderSubtle
                                        clip: true

                                        Image {
                                            anchors.fill: parent
                                            visible: Boolean(modelData.coverUrl && modelData.coverUrl.length > 0)
                                            source: modelData.coverUrl || ""
                                            fillMode: Image.PreserveAspectCrop
                                            smooth: true
                                            mipmap: true
                                        }
                                        Text {
                                            anchors.centerIn: parent
                                            visible: !(modelData.coverUrl && modelData.coverUrl.length > 0)
                                            text: (modelData.title || "?").slice(0, 1).toUpperCase()
                                            color: root.accentCyan
                                            font.pixelSize: 18
                                            font.bold: true
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 3
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            Text {
                                                text: (modelData.favorite ? "★ " : "") + modelData.title
                                                color: root.textPrimary
                                                font.pixelSize: 14
                                                font.bold: true
                                                Layout.fillWidth: true
                                            }
                                            Text {
                                                text: modelData.author + " • " + modelData.genre + " • " + modelData.statusLabel
                                                      + (modelData.rating > 0 ? (" • " + modelData.rating + "★") : "")
                                                color: root.accentCyan
                                                font.pixelSize: 11
                                            }
                                        }
                                        RowLayout {
                                            spacing: 6
                                            Button {
                                                text: "Kapak Bul"
                                                onClicked: ReadSpace.fetchBookCoverOnline(modelData.id)
                                            }
                                            Button {
                                                text: "Kapak Seç"
                                                onClicked: {
                                                    root.targetBookId = modelData.id
                                                    coverFileDialog.open()
                                                }
                                            }
                                        }
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Text {
                                        text: modelData.currentPage + "/" + modelData.totalPages + " s."
                                              + (modelData.seriesName.length > 0 ? (" • Seri: " + modelData.seriesName + " #" + modelData.seriesOrder) : "")
                                              + (modelData.shelfName.length > 0 ? (" • Raf: " + modelData.shelfName) : "")
                                              + (modelData.loaned ? (" • ÖDÜNÇ: " + modelData.loanedTo) : "")
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                        Layout.fillWidth: true
                                    }
                                    Button {
                                        text: modelData.favorite ? "Favoriden Çıkar" : "Favori"
                                        onClicked: ReadSpace.toggleFavorite(modelData.id)
                                    }
                                    Button {
                                        visible: modelData.status === "want"
                                        text: "Okumaya Başla"
                                        onClicked: ReadSpace.setBookStatus(modelData.id, "reading")
                                    }
                                    Button {
                                        text: modelData.loaned ? "Teslim Al" : "Ödünç Ver"
                                        onClicked: {
                                            if (modelData.loaned) {
                                                ReadSpace.returnBook(modelData.id)
                                            } else {
                                                root.targetBookId = modelData.id
                                                root.targetBookTitle = modelData.title
                                                loanPersonField.text = ""
                                                loanNoteField.text = ""
                                                lendBookDialog.open()
                                            }
                                        }
                                    }
                                    Button {
                                        text: "Düzenle"
                                        onClicked: root.openEditBookDialog(modelData)
                                    }
                                    Button {
                                        text: "Sil"
                                        onClicked: ReadSpace.deleteBook(modelData.id)
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 2: Quotes & Reviews
            ScrollView {
                id: quoteScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: quoteScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: "Alıntılarda ara (metin, kitap, yazar, etiket)..."
                            onTextChanged: ReadSpace.quoteSearchQuery = text
                        }
                        Button {
                            text: "Markdown Dışa Aktar"
                            enabled: ReadSpace.quotes.length > 0
                            onClicked: exportQuotesMdDialog.open()
                        }
                        Button {
                            text: "+ Yeni Alıntı"
                            onClicked: {
                                root.targetBookId = ReadSpace.readingBooks.length > 0 ? ReadSpace.readingBooks[0].id : ""
                                root.targetBookTitle = ReadSpace.readingBooks.length > 0 ? ReadSpace.readingBooks[0].title : "Genel Not"
                                qPageField.text = "0"
                                qTextField.text = ""
                                qTagsField.text = ""
                                addQuoteDialog.open()
                            }
                        }
                    }

                    Rectangle {
                        visible: ReadSpace.quotes.length === 0
                        Layout.fillWidth: true
                        implicitHeight: 80
                        radius: 10
                        color: root.bgCard
                        border.width: 1
                        border.color: root.borderSubtle
                        Text {
                            anchors.centerIn: parent
                            text: "Henüz kayıtlı alıntı yok. Okuma masasında veya '+ Yeni Alıntı' butonuyla favori cümlelerini saklayabilirsin."
                            color: root.textSecondary
                            font.pixelSize: 12
                        }
                    }

                    Repeater {
                        model: ReadSpace.quotes
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: qcCol.implicitHeight + 22
                            radius: 12
                            color: root.bgCard
                            border.width: 1
                            border.color: root.accentViolet

                            ColumnLayout {
                                id: qcCol
                                anchors.fill: parent
                                anchors.margins: 11
                                spacing: 6

                                Text {
                                    text: "“" + modelData.text + "”"
                                    color: root.textPrimary
                                    font.pixelSize: 13
                                    font.italic: true
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: "— " + modelData.bookTitle
                                              + (modelData.bookAuthor.length > 0 ? (" (" + modelData.bookAuthor + ")") : "")
                                              + (modelData.pageNumber > 0 ? (" • s. " + modelData.pageNumber) : "")
                                              + (modelData.tags.length > 0 ? (" • #" + modelData.tags) : "")
                                        color: root.accentCyan
                                        font.pixelSize: 11
                                        Layout.fillWidth: true
                                    }
                                    Button {
                                        text: "Kart (PNG)"
                                        onClicked: {
                                            root.targetQuoteId = modelData.id
                                            exportQuotePngDialog.open()
                                        }
                                    }
                                    Button {
                                        text: "Kopyala"
                                        onClicked: ReadSpace.copyTextToClipboard("“" + modelData.text + "” — " + modelData.bookTitle)
                                    }
                                    Button {
                                        text: "Sil"
                                        onClicked: ReadSpace.deleteQuote(modelData.id)
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 3: Discovery, Reading DNA & Open Library Online Search
            ScrollView {
                id: discScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: discScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    // Reading DNA Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: dnaCol.implicitHeight + 22
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: root.accentCyan

                        ColumnLayout {
                            id: dnaCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 6

                            Text {
                                text: "Kişisel Okuma DNA'sı"
                                color: root.accentCyan
                                font.pixelSize: 14
                                font.bold: true
                            }
                            Text {
                                text: "Baskın Türler: " + ReadSpace.readingDna.topGenres
                                color: root.textPrimary
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                text: "Favori Yazarlar: " + ReadSpace.readingDna.topAuthors + " • Tempo: " + ReadSpace.readingDna.paceProfile
                                color: root.textSecondary
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    // Open Library Online Search
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: olCol.implicitHeight + 20
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: root.accentViolet

                        ColumnLayout {
                            id: olCol
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                TextField {
                                    id: onlineSearchField
                                    Layout.fillWidth: true
                                    placeholderText: "Open Library'de kitap, yazar veya ISBN ara (örn. Ursula Le Guin, Dune, 978...)..."
                                    onAccepted: ReadSpace.searchOnlineBooks(text)
                                }
                                Button {
                                    text: ReadSpace.onlineSearchBusy ? "Aranıyor..." : "İnternette Ara"
                                    enabled: !ReadSpace.onlineSearchBusy
                                    onClicked: ReadSpace.searchOnlineBooks(onlineSearchField.text)
                                }
                            }

                            Repeater {
                                model: ReadSpace.onlineResults
                                delegate: RowLayout {
                                    required property var modelData
                                    required property int index
                                    Layout.fillWidth: true
                                    Text {
                                        text: modelData.title + " — " + modelData.author
                                              + (modelData.publishYear > 0 ? (" (" + modelData.publishYear + ")") : "")
                                              + " • ~" + modelData.totalPages + " s."
                                        color: root.textPrimary
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Button {
                                        text: "+ Okunacaklara Ekle"
                                        onClicked: ReadSpace.addOnlineResultToLibrary(index, "want")
                                    }
                                }
                            }
                        }
                    }

                    Text {
                        text: "Okuma DNA'na Göre Akıllı Öneriler"
                        color: root.textPrimary
                        font.pixelSize: 15
                        font.bold: true
                    }

                    Repeater {
                        model: ReadSpace.recommendations
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: recItemCol.implicitHeight + 22
                            radius: 12
                            color: root.bgCard
                            border.width: 1
                            border.color: root.borderSubtle

                            ColumnLayout {
                                id: recItemCol
                                anchors.fill: parent
                                anchors.margins: 11
                                spacing: 5

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Text {
                                        text: modelData.title + " — " + modelData.author
                                        color: root.textPrimary
                                        font.pixelSize: 14
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: "%" + modelData.matchPct + " Uyum"
                                        color: root.accentEmerald
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                    Button {
                                        text: "+ Okunacaklara Ekle"
                                        onClicked: ReadSpace.addCatalogRecommendation(modelData.id, "want")
                                    }
                                    Button {
                                        text: "Şimdi Başla"
                                        onClicked: {
                                            ReadSpace.addCatalogRecommendation(modelData.id, "reading")
                                            root.activeTab = 0
                                        }
                                    }
                                }

                                Text {
                                    text: "Neden? " + modelData.reason + " • " + modelData.genre + " • " + modelData.totalPages + " s."
                                    color: root.accentCyan
                                    font.pixelSize: 11
                                }
                                Text {
                                    text: "Konu: " + modelData.pitch
                                    color: root.textPrimary
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                Rectangle {
                                    visible: Boolean(modelData.blurb && modelData.blurb.length > 0)
                                    Layout.fillWidth: true
                                    implicitHeight: blurbLbl.implicitHeight + 14
                                    radius: 8
                                    color: "#0C1528"
                                    border.width: 1
                                    border.color: "#33F59E0B"

                                    Rectangle {
                                        width: 3
                                        anchors.left: parent.left
                                        anchors.top: parent.top
                                        anchors.bottom: parent.bottom
                                        anchors.margins: 4
                                        radius: 2
                                        color: "#F59E0B"
                                    }

                                    Text {
                                        id: blurbLbl
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.leftMargin: 14
                                        anchors.rightMargin: 10
                                        text: modelData.blurb || ""
                                        color: "#FDE68A"
                                        font.pixelSize: 11
                                        font.italic: true
                                        wrapMode: Text.WordWrap
                                    }
                                }
                                Flow {
                                    visible: Boolean(modelData.themes && modelData.themes.length > 0)
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Repeater {
                                        model: modelData.themes || []
                                        delegate: Rectangle {
                                            required property string modelData
                                            radius: 10
                                            color: "#162440"
                                            border.color: "#3338BDF8"
                                            implicitHeight: 20
                                            implicitWidth: recThemeLbl.implicitWidth + 12
                                            Text {
                                                id: recThemeLbl
                                                anchors.centerIn: parent
                                                text: "#" + modelData
                                                color: "#7DD3FC"
                                                font.pixelSize: 10
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 4: Statistics
            ScrollView {
                id: statScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: statScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    Text {
                        text: "Kişisel Okuma İstatistikleri"
                        color: root.accentCyan
                        font.pixelSize: 15
                        font.bold: true
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 4
                        columnSpacing: 10
                        rowSpacing: 10

                        Repeater {
                            model: [
                                { label: "Toplam Kitap", val: String(ReadSpace.stats.totalBooks) },
                                { label: "Tamamlanan", val: String(ReadSpace.stats.finishedTotal) },
                                { label: "Okunan Sayfa", val: String(ReadSpace.stats.totalPagesRead) },
                                { label: "Okuma Serisi", val: ReadSpace.stats.streakDays + " gün" },
                                { label: "Okuma Hızı", val: ReadSpace.stats.pagesPerHour > 0 ? (ReadSpace.stats.pagesPerHour + " s/sa") : "—" },
                                { label: "Kayıtlı Alıntı", val: String(ReadSpace.stats.quoteCount) },
                                { label: "Ödünç Verilen", val: String(ReadSpace.stats.loanedCount) },
                                { label: "Yıllık Hedef", val: ReadSpace.stats.finishedThisYear + "/" + ReadSpace.yearlyGoal }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 74
                                radius: 10
                                color: root.bgCard
                                border.width: 1
                                border.color: root.borderSubtle

                                ColumnLayout {
                                    anchors.centerIn: parent
                                    spacing: 4
                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: modelData.val
                                        color: root.accentCyan
                                        font.pixelSize: 18
                                        font.bold: true
                                    }
                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: modelData.label
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: gbCol.implicitHeight + 22
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: root.borderSubtle

                        ColumnLayout {
                            id: gbCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 8

                            Text {
                                text: "Tür Dağılımı"
                                color: root.textPrimary
                                font.pixelSize: 14
                                font.bold: true
                            }
                            Text {
                                visible: ReadSpace.stats.genreBreakdown.length === 0
                                text: "Kitap ekledikçe tür dağılımın burada görünecek."
                                color: root.textSecondary
                                font.pixelSize: 12
                            }
                            Repeater {
                                model: ReadSpace.stats.genreBreakdown
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Text {
                                        text: modelData.genre
                                        color: root.textPrimary
                                        font.pixelSize: 12
                                        Layout.preferredWidth: 140
                                    }
                                    ProgressBar {
                                        Layout.fillWidth: true
                                        from: 0; to: 1
                                        value: modelData.ratio
                                    }
                                    Text {
                                        text: modelData.count + " kitap"
                                        color: root.accentViolet
                                        font.pixelSize: 11
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }
        }
    }

    // Dialog: Add / Edit Book
    Dialog {
        id: addBookDialog
        modal: true
        anchors.centerIn: parent
        width: 520
        title: root.editingBookId.length > 0 ? "Kitap Bilgilerini Düzenle" : "Kitaplığa Yeni Kitap Ekle"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Label { text: "Kitap Adı *"; color: root.textPrimary; font.pixelSize: 11; font.bold: true }
                TextField { id: abTitle; Layout.fillWidth: true; placeholderText: "Örn. Dune, Saatleri Ayarlama Enstitüsü" }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Label { text: "Yazar"; color: root.textPrimary; font.pixelSize: 11; font.bold: true }
                TextField { id: abAuthor; Layout.fillWidth: true; placeholderText: "Örn. Frank Herbert" }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label { text: "Tür / Kategori"; color: root.textPrimary; font.pixelSize: 11; font.bold: true }
                    ComboBox { id: abGenre; Layout.fillWidth: true; model: root.genreChoices }
                }

                ColumnLayout {
                    Layout.preferredWidth: 100
                    spacing: 3
                    Label { text: "Toplam Sayfa"; color: root.textPrimary; font.pixelSize: 11; font.bold: true }
                    TextField { id: abPages; Layout.fillWidth: true; placeholderText: "300"; text: "300" }
                }

                ColumnLayout {
                    visible: root.editingBookId.length > 0
                    Layout.preferredWidth: 100
                    spacing: 3
                    Label { text: "Okunan Sayfa"; color: root.textPrimary; font.pixelSize: 11; font.bold: true }
                    TextField { id: abCurrentPage; Layout.fillWidth: true; placeholderText: "0"; text: "0" }
                }

                ColumnLayout {
                    Layout.preferredWidth: 135
                    spacing: 3
                    Label { text: "Okuma Durumu"; color: root.textPrimary; font.pixelSize: 11; font.bold: true }
                    ComboBox { id: abStatus; Layout.fillWidth: true; model: root.statusLabels }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label { text: "Seri Adı (İsteğe Bağlı)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: abSeries; Layout.fillWidth: true; placeholderText: "Örn. Dune Serisi" }
                }

                ColumnLayout {
                    Layout.preferredWidth: 85
                    spacing: 3
                    Label { text: "Seri Sırası"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: abSeriesOrd; Layout.fillWidth: true; placeholderText: "0"; text: "0" }
                }

                ColumnLayout {
                    Layout.preferredWidth: 135
                    spacing: 3
                    Label { text: "Raf / Liste"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: abShelf; Layout.fillWidth: true; placeholderText: "Örn. Başucu Rafı" }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: "Tema Etiketleri (Seçin" + (root.selectedThemeTags.length > 0 ? " — " + root.selectedThemeTags.length + " seçili" : "") + ")"
                        color: root.textSecondary
                        font.pixelSize: 11
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    Button {
                        visible: root.selectedThemeTags.length > 0
                        text: "Temizle"
                        onClicked: root.selectedThemeTags = []
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: ReadSpace.availableThemes
                        delegate: Rectangle {
                            required property string modelData
                            property bool selected: root.hasThemeTag(modelData)
                            height: 26
                            width: tagChipLbl.implicitWidth + 18
                            radius: 13
                            color: selected ? "#1D4ED8" : "#0F172A"
                            border.width: 1
                            border.color: selected ? "#38BDF8" : "#334155"

                            Text {
                                id: tagChipLbl
                                anchors.centerIn: parent
                                text: (parent.selected ? "✓ " : "#") + modelData
                                color: parent.selected ? "#FFFFFF" : "#CBD5E1"
                                font.pixelSize: 11
                                font.bold: parent.selected
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.toggleThemeTag(modelData)
                            }
                        }
                    }
                }
            }
        }

        onAccepted: {
            const statusCode = root.statusCodes[abStatus.currentIndex] || "want"
            const totalPg = Number(abPages.text) || 250
            const currPg = Number(abCurrentPage.text) || 0
            const serOrd = Number(abSeriesOrd.text) || 0
            const joinedTags = root.selectedThemeTags.join(", ")

            if (root.editingBookId.length > 0) {
                ReadSpace.updateBook(root.editingBookId, abTitle.text, abAuthor.text, abGenre.currentText,
                                     totalPg, currPg, statusCode, abSeries.text, serOrd, -1, joinedTags, abShelf.text)
            } else {
                ReadSpace.addBook(abTitle.text, abAuthor.text, abGenre.currentText, totalPg,
                                  statusCode, abSeries.text, serOrd, 0, joinedTags, abShelf.text)
            }
            root.editingBookId = ""
        }
    }

    // Dialog: Lend Book
    Dialog {
        id: lendBookDialog
        modal: true
        anchors.centerIn: parent
        width: 420
        title: "Kitap Ödünç Ver — " + root.targetBookTitle
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: loanPersonField; Layout.fillWidth: true; placeholderText: "Kime verildi? (Ad Soyad)" }
            TextField { id: loanNoteField; Layout.fillWidth: true; placeholderText: "Not (isteğe bağlı, örn. 2 haftalığına)" }
        }
        onAccepted: ReadSpace.lendBook(root.targetBookId, loanPersonField.text, loanNoteField.text)
    }

    // Dialog: Add Quote
    Dialog {
        id: addQuoteDialog
        modal: true
        anchors.centerIn: parent
        width: 460
        title: "Alıntı Ekle — " + root.targetBookTitle
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: qPageField; Layout.fillWidth: true; placeholderText: "Sayfa numarası" }
            TextArea { id: qTextField; Layout.fillWidth: true; Layout.preferredHeight: 90; placeholderText: "Alıntı metnini yaz..." }
            TextField { id: qTagsField; Layout.fillWidth: true; placeholderText: "Etiketler (örn. özgürlük, hayat, felsefe)" }
        }
        onAccepted: ReadSpace.addQuote(root.targetBookId, Number(qPageField.text) || 0, qTextField.text, qTagsField.text)
    }

    FileDialog {
        id: coverFileDialog
        title: "Kitap Kapağı Seç"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: ReadSpace.setBookCoverFromFile(root.targetBookId, selectedFile)
    }

    FileDialog {
        id: exportQuotesMdDialog
        title: "Alıntıları Markdown Olarak Dışa Aktar"
        fileMode: FileDialog.SaveFile
        nameFilters: ["Markdown (*.md)"]
        onAccepted: ReadSpace.exportQuotesMarkdown(selectedFile)
    }

    FileDialog {
        id: exportQuotePngDialog
        title: "Alıntı Kartını PNG Olarak Kaydet"
        fileMode: FileDialog.SaveFile
        nameFilters: ["PNG Görseli (*.png)"]
        onAccepted: ReadSpace.exportQuoteCardPng(root.targetQuoteId, selectedFile)
    }

    // Dialog: Review Book
    Dialog {
        id: reviewDialog
        modal: true
        anchors.centerIn: parent
        width: 440
        title: "Kitap Değerlendirmesi — " + root.targetBookTitle
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            RowLayout {
                Label { text: "Genel Puan (1-5★):"; color: root.textPrimary }
                SpinBox { id: revRating; from: 1; to: 5; value: 5 }
            }
            RowLayout {
                Label { text: "Akıcılık / Derinlik / Üslup:"; color: root.textSecondary }
                SpinBox { id: revPacing; from: 1; to: 5; value: 5 }
                SpinBox { id: revDepth; from: 1; to: 5; value: 5 }
                SpinBox { id: revStyle; from: 1; to: 5; value: 5 }
            }
            TextArea { id: revTextField; Layout.fillWidth: true; Layout.preferredHeight: 80; placeholderText: "Kişisel değerlendirme notun..." }
        }
        onAccepted: ReadSpace.reviewBook(root.targetBookId, revRating.value, revPacing.value, revDepth.value, revStyle.value, revTextField.text)
    }

    // Dialog: Finish Reading Session
    Dialog {
        id: finishSessionDialog
        modal: true
        anchors.centerIn: parent
        width: 380
        title: "Okuma Oturumunu Kaydet (" + ReadSpace.sessionElapsedText + ")"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label { text: "Bu oturumda kaç sayfa okudun?"; color: root.textPrimary }
            TextField { id: sessionPagesField; Layout.fillWidth: true; text: "20" }
        }
        onAccepted: ReadSpace.finishSession(Number(sessionPagesField.text) || 0)
    }

    // Animated Startup Logo Splash Overlay
    Rectangle {
        id: splashOverlay
        anchors.fill: parent
        z: 999
        color: "#060A15"
        visible: opacity > 0.01
        opacity: 1.0

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16

            Image {
                source: "qrc:/icons/zethropol-read-space.png"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 210
                Layout.preferredHeight: 210
                fillMode: Image.PreserveAspectFit
                smooth: true
                scale: 0.86

                NumberAnimation on scale {
                    from: 0.84
                    to: 1.0
                    duration: 520
                    easing.type: Easing.OutBack
                    running: true
                }
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Zethropol ReadSpace"
                color: root.textPrimary
                font.pixelSize: 24
                font.bold: true
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Okuma, Kitaplık, Alıntılar ve Adaptif Keşif Merkezi"
                color: root.accentCyan
                font.pixelSize: 13
            }
        }

        SequentialAnimation {
            running: true
            PauseAnimation { duration: 950 }
            NumberAnimation {
                target: splashOverlay
                property: "opacity"
                from: 1.0
                to: 0.0
                duration: 380
                easing.type: Easing.InOutQuad
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: splashOverlay.opacity = 0.0
        }
    }
}
