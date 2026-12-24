#include "CaptureEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace zethropol::lens {

namespace {

bool runCommand(const QString &program,
                const QStringList &args,
                int timeoutMs,
                QString *stdOut,
                QString *stdErr,
                int *exitCode) {
    QProcess proc;
    proc.start(program, args);
    if (!proc.waitForStarted(3000)) {
        if (stdErr) *stdErr = proc.errorString();
        return false;
    }
    if (!proc.waitForFinished(timeoutMs)) {
        proc.kill();
        proc.waitForFinished(1000);
        if (stdErr) *stdErr = QStringLiteral("İşlem zaman aşımına uğradı.");
        return false;
    }
    if (stdOut) *stdOut = QString::fromUtf8(proc.readAllStandardOutput());
    if (stdErr) *stdErr = QString::fromUtf8(proc.readAllStandardError());
    if (exitCode) *exitCode = proc.exitCode();
    return true;
}

} // namespace

QString CaptureEngine::detectBestTesseractLangs() {
    const QString tess = QStandardPaths::findExecutable(QStringLiteral("tesseract"));
    if (tess.isEmpty()) {
        return QStringLiteral("eng");
    }
    QString out;
    int code = -1;
    if (!runCommand(tess, {QStringLiteral("--list-langs")}, 3000, &out, nullptr, &code) || code != 0) {
        return QStringLiteral("eng");
    }
    const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    bool hasTur = false;
    bool hasEng = false;
    for (const QString &line : lines) {
        const QString l = line.trimmed();
        if (l == QStringLiteral("tur")) hasTur = true;
        if (l == QStringLiteral("eng")) hasEng = true;
    }
    if (hasTur && hasEng) return QStringLiteral("tur+eng");
    if (hasTur) return QStringLiteral("tur");
    return QStringLiteral("eng");
}

CaptureResult CaptureEngine::extractFromImageFile(const QString &imagePath) {
    CaptureResult res;
    if (!QFileInfo::exists(imagePath)) {
        res.errorMessage = QStringLiteral("Görüntü dosyası bulunamadı.");
        return res;
    }

    // 1. Try QR / Barcode first via zbarimg
    const QString zbar = QStandardPaths::findExecutable(QStringLiteral("zbarimg"));
    if (!zbar.isEmpty()) {
        QString out;
        int code = -1;
        if (runCommand(zbar, {QStringLiteral("--quiet"), QStringLiteral("--raw"), imagePath}, 5000, &out, nullptr, &code)) {
            const QString decoded = out.trimmed();
            if (code == 0 && !decoded.isEmpty()) {
                res.ok = true;
                res.fromQr = true;
                res.text = decoded;
                return res;
            }
        }
    }

    // 2. Fallback to OCR via tesseract
    const QString tess = QStandardPaths::findExecutable(QStringLiteral("tesseract"));
    if (tess.isEmpty()) {
        res.errorMessage = QStringLiteral("OCR motoru (tesseract) sistemde bulunamadı.");
        return res;
    }

    const QString langs = detectBestTesseractLangs();
    QString out;
    QString err;
    int code = -1;
    if (!runCommand(tess,
                    {imagePath, QStringLiteral("stdout"), QStringLiteral("-l"), langs, QStringLiteral("--psm"), QStringLiteral("6")},
                    10000,
                    &out,
                    &err,
                    &code)) {
        res.errorMessage = QStringLiteral("OCR çalıştırılamadı: %1").arg(err);
        return res;
    }

    const QString text = out.trimmed();
    if (text.isEmpty()) {
        res.errorMessage = QStringLiteral("Seçilen alanda okunabilir metin veya QR kod bulunamadı.");
        return res;
    }

    res.ok = true;
    res.fromQr = false;
    res.text = text;
    return res;
}

CaptureResult CaptureEngine::captureRegionAndExtract(int timeoutMs) {
    CaptureResult res;
    const QString spectacle = QStandardPaths::findExecutable(QStringLiteral("spectacle"));
    if (spectacle.isEmpty()) {
        res.errorMessage = QStringLiteral("Ekran bölgesi seçici (spectacle) bulunamadı.");
        return res;
    }

    QTemporaryFile tmp(QDir::tempPath() + QStringLiteral("/zethropol-lens-XXXXXX.png"));
    tmp.setAutoRemove(true);
    if (!tmp.open()) {
        res.errorMessage = QStringLiteral("Geçici görüntü dosyası oluşturulamadı.");
        return res;
    }
    const QString tmpPath = tmp.fileName();
    tmp.close();

    QString err;
    int code = -1;
    const bool started = runCommand(
        spectacle,
        {QStringLiteral("-r"), QStringLiteral("-b"), QStringLiteral("-n"), QStringLiteral("-o"), tmpPath},
        timeoutMs,
        nullptr,
        &err,
        &code);

    if (!started) {
        res.errorMessage = QStringLiteral("Ekran seçimi başlatılamadı: %1").arg(err);
        return res;
    }

    if (code != 0 || QFileInfo(tmpPath).size() == 0) {
        res.cancelled = true;
        return res;
    }

    return extractFromImageFile(tmpPath);
}

} // namespace zethropol::lens
