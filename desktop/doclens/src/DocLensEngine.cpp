#include "DocLensEngine.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <QVariantMap>

DocLensEngine::DocLensEngine(QObject *parent)
    : QObject(parent)
{
    m_tesseractAvailable = !QStandardPaths::findExecutable(QStringLiteral("tesseract")).isEmpty();
    m_popplerAvailable = !QStandardPaths::findExecutable(QStringLiteral("pdftotext")).isEmpty()
                         && !QStandardPaths::findExecutable(QStringLiteral("pdftoppm")).isEmpty();
    m_ocrmypdfAvailable = !QStandardPaths::findExecutable(QStringLiteral("ocrmypdf")).isEmpty();
    m_saneAvailable = !QStandardPaths::findExecutable(QStringLiteral("scanimage")).isEmpty();
}

QString DocLensEngine::normalizePath(const QString &pathOrUrl)
{
    const QString trimmed = pathOrUrl.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        return QUrl(trimmed).toLocalFile();
    }
    return trimmed;
}

QString DocLensEngine::detectDocumentType(const QString &filePath)
{
    const QString ext = QFileInfo(filePath).suffix().toLower();
    if (ext == QStringLiteral("pdf")) {
        return QStringLiteral("PDF");
    }
    if (ext == QStringLiteral("png") || ext == QStringLiteral("jpg") || ext == QStringLiteral("jpeg")
        || ext == QStringLiteral("webp") || ext == QStringLiteral("bmp") || ext == QStringLiteral("tif")
        || ext == QStringLiteral("tiff")) {
        return QStringLiteral("Image");
    }
    if (ext == QStringLiteral("txt") || ext == QStringLiteral("md") || ext == QStringLiteral("csv")) {
        return QStringLiteral("Text");
    }
    return QStringLiteral("Unknown");
}

void DocLensEngine::setOcrLanguage(const QString &lang)
{
    if (m_ocrLanguage == lang || lang.trimmed().isEmpty()) {
        return;
    }
    m_ocrLanguage = lang.trimmed();
    emit ocrLanguageChanged();
}

void DocLensEngine::setExtractedText(const QString &text)
{
    if (m_extractedText == text) {
        return;
    }
    analyzeText(text);
}

void DocLensEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusMessageChanged();
}

void DocLensEngine::setBusy(bool b)
{
    if (m_busy == b) {
        return;
    }
    m_busy = b;
    emit busyChanged();
}

bool DocLensEngine::openDocument(const QString &filePathOrUrl)
{
    const QString path = normalizePath(filePathOrUrl);
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile()) {
        setStatus(QStringLiteral("Dosya bulunamadı: %1").arg(path));
        return false;
    }

    m_sourcePath = fi.absoluteFilePath();
    m_sourceFileName = fi.fileName();
    m_documentType = detectDocumentType(m_sourcePath);
    m_previewImageUrl = (m_documentType == QStringLiteral("Image"))
                            ? QUrl::fromLocalFile(m_sourcePath).toString()
                            : QString();

    emit documentChanged();
    return runOcr();
}

QString DocLensEngine::runTesseractOnImage(const QString &imagePath,
                                           const QString &lang,
                                           QString *errOut) const
{
    auto execTess = [&](const QString &tryLang) -> QPair<bool, QString> {
        QProcess proc;
        proc.start(QStringLiteral("tesseract"), {imagePath, QStringLiteral("stdout"), QStringLiteral("-l"), tryLang});
        if (!proc.waitForFinished(30000)) {
            return {false, QStringLiteral("Tesseract zaman aşımına uğradı.")};
        }
        if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
            return {false, QString::fromUtf8(proc.readAllStandardError()).trimmed()};
        }
        return {true, QString::fromUtf8(proc.readAllStandardOutput())};
    };

    auto res = execTess(lang);
    if (!res.first && lang != QStringLiteral("eng")) {
        res = execTess(QStringLiteral("eng"));
    }
    if (!res.first) {
        if (errOut) {
            *errOut = res.second;
        }
        return {};
    }
    return res.second;
}

bool DocLensEngine::runOcr()
{
    if (m_sourcePath.isEmpty()) {
        setStatus(QStringLiteral("Önce bir belge açın."));
        return false;
    }

    setBusy(true);
    QString text;
    QString err;

    if (m_documentType == QStringLiteral("Text")) {
        QFile f(m_sourcePath);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            text = QString::fromUtf8(f.readAll());
        } else {
            err = QStringLiteral("Metin dosyası okunamadı.");
        }
    } else if (m_documentType == QStringLiteral("Image")) {
        if (!m_tesseractAvailable) {
            err = QStringLiteral("tesseract kurulu değil.");
        } else {
            text = runTesseractOnImage(m_sourcePath, m_ocrLanguage, &err);
        }
    } else if (m_documentType == QStringLiteral("PDF")) {
        if (m_popplerAvailable) {
            QProcess pdfText;
            pdfText.start(QStringLiteral("pdftotext"), {QStringLiteral("-layout"), m_sourcePath, QStringLiteral("-")});
            if (pdfText.waitForFinished(20000) && pdfText.exitCode() == 0) {
                text = QString::fromUtf8(pdfText.readAllStandardOutput());
            }
        }
        if (text.trimmed().isEmpty() && m_popplerAvailable && m_tesseractAvailable) {
            QTemporaryDir tmpDir;
            if (tmpDir.isValid()) {
                const QString prefix = tmpDir.filePath(QStringLiteral("page"));
                QProcess render;
                render.start(QStringLiteral("pdftoppm"), {QStringLiteral("-png"), QStringLiteral("-r"), QStringLiteral("200"), m_sourcePath, prefix});
                if (render.waitForFinished(30000) && render.exitCode() == 0) {
                    QDir dir(tmpDir.path());
                    const QStringList pages = dir.entryList({QStringLiteral("page-*.png")}, QDir::Files, QDir::Name);
                    QStringList chunks;
                    for (const QString &pageFile : pages) {
                        const QString pageText = runTesseractOnImage(dir.filePath(pageFile), m_ocrLanguage, &err);
                        if (!pageText.trimmed().isEmpty()) {
                            chunks.append(pageText.trimmed());
                        }
                    }
                    text = chunks.join(QStringLiteral("\n\n"));
                }
            }
        }
    } else {
        err = QStringLiteral("Desteklenmeyen dosya türü: %1").arg(m_sourceFileName);
    }

    setBusy(false);

    if (!err.isEmpty() && text.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Hata: %1").arg(err));
        return false;
    }

    analyzeText(text);
    setStatus(QStringLiteral("Tamamlandı: %1 (%2 alan, %3 tablo satırı algılandı).")
                  .arg(m_sourceFileName)
                  .arg(m_detectedFields.size())
                  .arg(m_detectedTableRows.size()));
    return true;
}

void DocLensEngine::analyzeText(const QString &text)
{
    m_extractedText = text;
    m_detectedFields.clear();
    m_detectedTableRows.clear();

    QSet<QString> seen;
    auto addField = [&](const QString &category, const QString &value) {
        const QString clean = value.trimmed();
        const QString key = category + QLatin1Char('|') + clean;
        if (clean.isEmpty() || seen.contains(key)) {
            return;
        }
        seen.insert(key);
        QVariantMap item;
        item.insert(QStringLiteral("category"), category);
        item.insert(QStringLiteral("value"), clean);
        m_detectedFields.append(item);
    };

    const QList<QPair<QString, QRegularExpression>> patterns = {
        {QStringLiteral("IBAN"),
         QRegularExpression(QStringLiteral("\\bTR\\d{2}(?:[ \\-]?\\d{4}){5}[ \\-]?\\d{2}\\b"))},
        {QStringLiteral("E-posta"),
         QRegularExpression(QStringLiteral("\\b[A-Za-z0-9._%+\\-]+@[A-Za-z0-9.\\-]+\\.[A-Za-z]{2,}\\b"))},
        {QStringLiteral("Tarih"),
         QRegularExpression(QStringLiteral("\\b(?:\\d{2}[./-]\\d{2}[./-]\\d{4}|\\d{4}-\\d{2}-\\d{2})\\b"))},
        {QStringLiteral("Tutar"),
         QRegularExpression(QStringLiteral("(?:₺|\\$|€)\\s?\\d[\\d.,]*|\\b\\d[\\d.,]*\\s?(?:TL|TRY|USD|EUR|₺|\\$|€)\\b"))},
        {QStringLiteral("Telefon"),
         QRegularExpression(QStringLiteral("(?:\\+90|0)\\s?5\\d{2}[\\s\\-]?\\d{3}[\\s\\-]?\\d{2}[\\s\\-]?\\d{2}\\b"))},
    };

    for (const auto &p : patterns) {
        auto it = p.second.globalMatch(text);
        while (it.hasNext()) {
            addField(p.first, it.next().captured(0));
        }
    }

    // Detect table-like rows (pipe-delimited, tab-delimited, or multi-space aligned columns)
    const QRegularExpression multiSpace(QStringLiteral("\\s{2,}"));
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith(QStringLiteral("---"))) {
            continue;
        }
        QStringList cols;
        if (line.contains(QLatin1Char('|'))) {
            const QStringList parts = line.split(QLatin1Char('|'), Qt::SkipEmptyParts);
            for (const QString &c : parts) {
                const QString t = c.trimmed();
                if (!t.isEmpty() && !t.startsWith(QStringLiteral("---"))) {
                    cols.append(t);
                }
            }
        } else if (line.contains(QLatin1Char('\t'))) {
            cols = line.split(QLatin1Char('\t'), Qt::SkipEmptyParts);
        } else if (multiSpace.match(line).hasMatch()) {
            cols = line.split(multiSpace, Qt::SkipEmptyParts);
        }

        if (cols.size() >= 2) {
            QVariantMap row;
            row.insert(QStringLiteral("columns"), cols);
            row.insert(QStringLiteral("summary"), cols.join(QStringLiteral("  |  ")));
            m_detectedTableRows.append(row);
        }
    }

    emit analysisChanged();
}

bool DocLensEngine::exportAs(const QString &format, const QString &outputPathOrUrl)
{
    const QString outPath = normalizePath(outputPathOrUrl);
    if (outPath.isEmpty()) {
        setStatus(QStringLiteral("Geçersiz dışa aktarım yolu."));
        return false;
    }

    const QString fmt = format.trimmed().toLower();
    QByteArray content;

    if (fmt == QStringLiteral("txt")) {
        content = m_extractedText.toUtf8();
    } else if (fmt == QStringLiteral("md") || fmt == QStringLiteral("markdown")) {
        QString md;
        md += QStringLiteral("# %1\n\n").arg(m_sourceFileName.isEmpty() ? QStringLiteral("Belge") : m_sourceFileName);
        if (!m_detectedFields.isEmpty()) {
            md += QStringLiteral("## Algılanan Alanlar\n");
            for (const QVariant &v : m_detectedFields) {
                const QVariantMap m = v.toMap();
                md += QStringLiteral("- **%1:** %2\n")
                          .arg(m.value(QStringLiteral("category")).toString(),
                               m.value(QStringLiteral("value")).toString());
            }
            md += QStringLiteral("\n");
        }
        md += QStringLiteral("## Çıkarılan Metin\n\n") + m_extractedText + QStringLiteral("\n");
        content = md.toUtf8();
    } else if (fmt == QStringLiteral("json")) {
        QJsonObject root;
        root.insert(QStringLiteral("source"), m_sourceFileName);
        root.insert(QStringLiteral("document_type"), m_documentType);
        root.insert(QStringLiteral("ocr_language"), m_ocrLanguage);
        root.insert(QStringLiteral("extracted_text"), m_extractedText);

        QJsonArray fieldsArr;
        for (const QVariant &v : m_detectedFields) {
            fieldsArr.append(QJsonObject::fromVariantMap(v.toMap()));
        }
        root.insert(QStringLiteral("fields"), fieldsArr);

        QJsonArray tableArr;
        for (const QVariant &v : m_detectedTableRows) {
            const QStringList cols = v.toMap().value(QStringLiteral("columns")).toStringList();
            QJsonArray rowArr;
            for (const QString &c : cols) {
                rowArr.append(c);
            }
            tableArr.append(rowArr);
        }
        root.insert(QStringLiteral("table_rows"), tableArr);
        content = QJsonDocument(root).toJson(QJsonDocument::Indented);
    } else if (fmt == QStringLiteral("csv")) {
        QString csv;
        auto escapeCsv = [](QString s) {
            s.replace(QLatin1Char('"'), QStringLiteral("\"\""));
            return QLatin1Char('"') + s + QLatin1Char('"');
        };
        if (!m_detectedTableRows.isEmpty()) {
            for (const QVariant &v : m_detectedTableRows) {
                const QStringList cols = v.toMap().value(QStringLiteral("columns")).toStringList();
                QStringList escaped;
                for (const QString &c : cols) {
                    escaped.append(escapeCsv(c));
                }
                csv += escaped.join(QLatin1Char(',')) + QLatin1Char('\n');
            }
        } else {
            csv += QStringLiteral("\"Kategori\",\"Değer\"\n");
            for (const QVariant &v : m_detectedFields) {
                const QVariantMap m = v.toMap();
                csv += escapeCsv(m.value(QStringLiteral("category")).toString()) + QLatin1Char(',')
                       + escapeCsv(m.value(QStringLiteral("value")).toString()) + QLatin1Char('\n');
            }
        }
        content = csv.toUtf8();
    } else {
        setStatus(QStringLiteral("Desteklenmeyen dışa aktarım biçimi: %1").arg(format));
        return false;
    }

    QFile out(outPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatus(QStringLiteral("Dosya yazılamadı: %1").arg(outPath));
        return false;
    }
    out.write(content);
    out.close();
    setStatus(QStringLiteral("Dışa aktarıldı (%1): %2").arg(fmt.toUpper(), outPath));
    return true;
}

bool DocLensEngine::exportSearchablePdf(const QString &outputPathOrUrl)
{
    const QString outPath = normalizePath(outputPathOrUrl);
    if (m_sourcePath.isEmpty() || outPath.isEmpty()) {
        setStatus(QStringLiteral("Aranabilir PDF için önce belge seçin."));
        return false;
    }

    if (m_documentType == QStringLiteral("Image")) {
        if (!m_tesseractAvailable) {
            setStatus(QStringLiteral("Aranabilir PDF için tesseract gereklidir."));
            return false;
        }
        QString base = outPath;
        if (base.endsWith(QStringLiteral(".pdf"), Qt::CaseInsensitive)) {
            base.chop(4);
        }
        QProcess proc;
        proc.start(QStringLiteral("tesseract"), {m_sourcePath, base, QStringLiteral("-l"), m_ocrLanguage, QStringLiteral("pdf")});
        if (!proc.waitForFinished(30000) || proc.exitCode() != 0) {
            setStatus(QStringLiteral("Aranabilir PDF oluşturulamadı."));
            return false;
        }
        setStatus(QStringLiteral("Aranabilir PDF oluşturuldu: %1.pdf").arg(base));
        return true;
    }

    if (m_documentType == QStringLiteral("PDF") && m_ocrmypdfAvailable) {
        QProcess proc;
        proc.start(QStringLiteral("ocrmypdf"), {QStringLiteral("--skip-text"), QStringLiteral("-l"), m_ocrLanguage, m_sourcePath, outPath});
        if (!proc.waitForFinished(60000) || proc.exitCode() != 0) {
            setStatus(QStringLiteral("ocrmypdf işlemi başarısız oldu."));
            return false;
        }
        setStatus(QStringLiteral("Aranabilir PDF oluşturuldu: %1").arg(outPath));
        return true;
    }

    setStatus(QStringLiteral("Çok sayfalı PDF OCR için ocrmypdf paketi önerilir; görsellerde tesseract doğrudan çalışır."));
    return false;
}

void DocLensEngine::copyTextToClipboard()
{
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(m_extractedText);
        setStatus(QStringLiteral("Çıkarılan metin panoya kopyalandı."));
    }
}

QStringList DocLensEngine::detectScanners() const
{
    if (!m_saneAvailable) {
        return {};
    }
    QProcess proc;
    proc.start(QStringLiteral("scanimage"), {QStringLiteral("-L")});
    if (!proc.waitForFinished(10000) || proc.exitCode() != 0) {
        return {};
    }
    const QString out = QString::fromUtf8(proc.readAllStandardOutput());
    QStringList devices;
    for (const QString &line : out.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        if (line.trimmed().startsWith(QStringLiteral("device "))) {
            devices.append(line.trimmed());
        }
    }
    return devices;
}

bool DocLensEngine::scanFromScanner()
{
    if (!m_saneAvailable) {
        setStatus(QStringLiteral("SANE tarayıcı aracı (scanimage) kurulu değil."));
        return false;
    }

    setBusy(true);
    const QString scanPath = QDir::temp().filePath(QStringLiteral("zethropol-doclens-scan.png"));
    QProcess proc;
    proc.setStandardOutputFile(scanPath);
    proc.start(QStringLiteral("scanimage"),
               {QStringLiteral("--format=png"), QStringLiteral("--resolution=200")});
    const bool finished = proc.waitForFinished(45000);
    setBusy(false);

    if (!finished || proc.exitCode() != 0 || !QFileInfo::exists(scanPath)) {
        setStatus(QStringLiteral("Tarayıcıdan görüntü alınamadı (bağlı SANE tarayıcı bulunamadı)."));
        return false;
    }

    return openDocument(scanPath);
}

int DocLensEngine::processFolderBatch(const QString &inputFolderOrUrl,
                                      const QString &outputFolderOrUrl,
                                      const QString &format)
{
    const QString inPath = normalizePath(inputFolderOrUrl);
    const QString outPath = normalizePath(outputFolderOrUrl);
    QDir inDir(inPath);
    if (!inDir.exists()) {
        setStatus(QStringLiteral("Giriş klasörü bulunamadı: %1").arg(inPath));
        return 0;
    }
    QDir outDir(outPath);
    if (!outDir.exists() && !QDir().mkpath(outPath)) {
        setStatus(QStringLiteral("Çıkış klasörü oluşturulamadı: %1").arg(outPath));
        return 0;
    }

    const QStringList filters = {
        QStringLiteral("*.pdf"), QStringLiteral("*.png"), QStringLiteral("*.jpg"),
        QStringLiteral("*.jpeg"), QStringLiteral("*.webp"), QStringLiteral("*.bmp"),
        QStringLiteral("*.tif"), QStringLiteral("*.tiff"), QStringLiteral("*.txt"),
        QStringLiteral("*.md")
    };
    const QFileInfoList files = inDir.entryInfoList(filters, QDir::Files, QDir::Name);
    int processed = 0;
    const QString ext = format.trimmed().toLower();

    for (const QFileInfo &fi : files) {
        if (openDocument(fi.absoluteFilePath())) {
            const QString target = outDir.filePath(fi.completeBaseName() + QLatin1Char('.') + ext);
            if (exportAs(ext, target)) {
                processed++;
            }
        }
    }

    m_batchSummary = QStringLiteral("Toplu işlem tamamlandı: %1 / %2 belge (%3).")
                         .arg(processed)
                         .arg(files.size())
                         .arg(ext.toUpper());
    setStatus(m_batchSummary);
    return processed;
}
