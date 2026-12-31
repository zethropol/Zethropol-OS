#include "CaptureEngine.h"
#include "ContextAnalyzer.h"
#include "HybridResolver.h"
#include "LensPopup.h"

#include <QApplication>
#include <QClipboard>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCursor>
#include <QIcon>
#include <QTimer>

using namespace zethropol::lens;

namespace {

void runRegionCapture(HybridResolver &resolver, LensPopup &popup) {
    const CaptureResult cap = CaptureEngine::captureRegionAndExtract();
    if (cap.cancelled) {
        QApplication::quit();
        return;
    }
    if (!cap.ok) {
        LensResult err;
        err.kind = ContextKind::Unknown;
        err.badge = QStringLiteral("HATA");
        err.sourceLabel = QStringLiteral("Yakala");
        err.title = QStringLiteral("Okunamadı");
        err.body = cap.errorMessage;
        err.isError = true;
        popup.setResult(err);
        popup.showNearCursor(QCursor::pos());
        return;
    }
    resolver.resolveText(cap.text, cap.fromQr);
}

} // namespace

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Zethropol"));
    app.setOrganizationDomain(QStringLiteral("zethropol.org"));
    app.setApplicationName(QStringLiteral("zethropol-context-lens"));
    app.setApplicationVersion(QStringLiteral("0.2.0"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-context-lens.png")));
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Zethropol OS Anlık 'Bu Nedir?' Ekran Merceği (Instant Context Lens)"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption regionOpt(QStringList{QStringLiteral("r"), QStringLiteral("region")},
                                 QStringLiteral("Ekran bölgesi seçerek QR veya OCR taraması yap"));
    QCommandLineOption clipboardOpt(QStringList{QStringLiteral("c"), QStringLiteral("clipboard")},
                                    QStringLiteral("Sistem panosundaki metni çözümle"));
    QCommandLineOption textOpt(QStringList{QStringLiteral("t"), QStringLiteral("text")},
                               QStringLiteral("Verilen metni doğrudan çözümle"),
                               QStringLiteral("metin"));
    QCommandLineOption imageOpt(QStringList{QStringLiteral("i"), QStringLiteral("image")},
                                QStringLiteral("Verilen görüntü dosyasından QR/OCR oku"),
                                QStringLiteral("dosya"));
    QCommandLineOption offlineOpt(QStringList{QStringLiteral("offline")},
                                  QStringLiteral("Yalnızca yerel (çevrimdışı) çözümleme kullan"));

    parser.addOption(regionOpt);
    parser.addOption(clipboardOpt);
    parser.addOption(textOpt);
    parser.addOption(imageOpt);
    parser.addOption(offlineOpt);
    parser.process(app);

    HybridResolver resolver;
    resolver.setOfflineOnly(parser.isSet(offlineOpt));

    LensPopup popup;
    const QPoint launchCursor = QCursor::pos();

    QObject::connect(&resolver, &HybridResolver::resolved, &popup, [&popup, launchCursor](const LensResult &res) {
        popup.setResult(res);
        if (!popup.isVisible()) {
            popup.showNearCursor(launchCursor);
        }
    });

    QObject::connect(&popup, &LensPopup::regionCaptureRequested, &app, [&resolver, &popup]() {
        QTimer::singleShot(120, &popup, [&resolver, &popup]() {
            runRegionCapture(resolver, popup);
        });
    });

    QObject::connect(&popup, &LensPopup::popupClosed, &app, &QApplication::quit);

    if (parser.isSet(imageOpt)) {
        const CaptureResult cap = CaptureEngine::extractFromImageFile(parser.value(imageOpt));
        if (!cap.ok) {
            LensResult err;
            err.badge = QStringLiteral("HATA");
            err.sourceLabel = QStringLiteral("Görüntü");
            err.title = QStringLiteral("Okunamadı");
            err.body = cap.errorMessage;
            err.isError = true;
            popup.setResult(err);
            popup.showNearCursor(launchCursor);
        } else {
            resolver.resolveText(cap.text, cap.fromQr);
        }
    } else if (parser.isSet(textOpt)) {
        resolver.resolveText(parser.value(textOpt), false);
    } else if (parser.isSet(regionOpt)) {
        runRegionCapture(resolver, popup);
    } else if (parser.isSet(clipboardOpt)) {
        const QString clip = QApplication::clipboard()->text(QClipboard::Clipboard);
        resolver.resolveText(clip, false);
    } else {
        // Smart default: check primary selection first, otherwise launch region capture
        QString selected;
        if (QApplication::clipboard()->supportsSelection()) {
            selected = QApplication::clipboard()->text(QClipboard::Selection).trimmed();
        }
        if (!selected.isEmpty()) {
            resolver.resolveText(selected, false);
        } else {
            runRegionCapture(resolver, popup);
        }
    }

    return app.exec();
}
