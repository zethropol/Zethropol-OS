#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

class DocLensEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString sourcePath READ sourcePath NOTIFY documentChanged)
    Q_PROPERTY(QString sourceFileName READ sourceFileName NOTIFY documentChanged)
    Q_PROPERTY(QString documentType READ documentType NOTIFY documentChanged)
    Q_PROPERTY(QString previewImageUrl READ previewImageUrl NOTIFY documentChanged)
    Q_PROPERTY(QString ocrLanguage READ ocrLanguage WRITE setOcrLanguage NOTIFY ocrLanguageChanged)
    Q_PROPERTY(QString extractedText READ extractedText WRITE setExtractedText NOTIFY analysisChanged)
    Q_PROPERTY(QVariantList detectedFields READ detectedFields NOTIFY analysisChanged)
    Q_PROPERTY(QVariantList detectedTableRows READ detectedTableRows NOTIFY analysisChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool tesseractAvailable READ tesseractAvailable CONSTANT)
    Q_PROPERTY(bool popplerAvailable READ popplerAvailable CONSTANT)
    Q_PROPERTY(bool ocrmypdfAvailable READ ocrmypdfAvailable CONSTANT)
    Q_PROPERTY(bool saneAvailable READ saneAvailable CONSTANT)
    Q_PROPERTY(QString batchSummary READ batchSummary NOTIFY statusMessageChanged)

public:
    explicit DocLensEngine(QObject *parent = nullptr);

    QString sourcePath() const { return m_sourcePath; }
    QString sourceFileName() const { return m_sourceFileName; }
    QString documentType() const { return m_documentType; }
    QString previewImageUrl() const { return m_previewImageUrl; }
    QString ocrLanguage() const { return m_ocrLanguage; }
    QString extractedText() const { return m_extractedText; }
    QVariantList detectedFields() const { return m_detectedFields; }
    QVariantList detectedTableRows() const { return m_detectedTableRows; }
    QString statusMessage() const { return m_statusMessage; }
    bool busy() const { return m_busy; }
    bool tesseractAvailable() const { return m_tesseractAvailable; }
    bool popplerAvailable() const { return m_popplerAvailable; }
    bool ocrmypdfAvailable() const { return m_ocrmypdfAvailable; }
    bool saneAvailable() const { return m_saneAvailable; }
    QString batchSummary() const { return m_batchSummary; }

    void setOcrLanguage(const QString &lang);
    void setExtractedText(const QString &text);

    Q_INVOKABLE bool openDocument(const QString &filePathOrUrl);
    Q_INVOKABLE bool runOcr();
    Q_INVOKABLE void analyzeText(const QString &text);
    Q_INVOKABLE bool exportAs(const QString &format, const QString &outputPathOrUrl);
    Q_INVOKABLE bool exportSearchablePdf(const QString &outputPathOrUrl);
    Q_INVOKABLE void copyTextToClipboard();
    Q_INVOKABLE QStringList detectScanners() const;
    Q_INVOKABLE bool scanFromScanner();
    Q_INVOKABLE int processFolderBatch(const QString &inputFolderOrUrl,
                                       const QString &outputFolderOrUrl,
                                       const QString &format);

    static QString normalizePath(const QString &pathOrUrl);
    static QString detectDocumentType(const QString &filePath);

signals:
    void documentChanged();
    void ocrLanguageChanged();
    void analysisChanged();
    void statusMessageChanged();
    void busyChanged();

private:
    void setStatus(const QString &msg);
    void setBusy(bool b);
    QString runTesseractOnImage(const QString &imagePath, const QString &lang, QString *errOut) const;

    QString m_sourcePath;
    QString m_sourceFileName;
    QString m_documentType;
    QString m_previewImageUrl;
    QString m_ocrLanguage = QStringLiteral("tur+eng");
    QString m_extractedText;
    QVariantList m_detectedFields;
    QVariantList m_detectedTableRows;
    QString m_statusMessage = QStringLiteral("PDF, fotoğraf veya metin belgesini sürükleyip bırakın.");
    bool m_busy = false;
    bool m_tesseractAvailable = false;
    bool m_popplerAvailable = false;
    bool m_ocrmypdfAvailable = false;
    bool m_saneAvailable = false;
    QString m_batchSummary;
};
