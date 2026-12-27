#include "ConversionEngine.h"
#include "ConverterStrip.h"
#include "CurrencyProvider.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QIcon>
#include <QTextStream>

using namespace zethropol::converter;

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("zethropol-quick-converter"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-quick-converter.png")));
    app.setQuitOnLastWindowClosed(true);

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Zethropol OS Evrensel Hızlı Hesap / Birim Şeridi (Quick Converter Strip)"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption queryOpt(QStringList{QStringLiteral("q"), QStringLiteral("query")},
                                QStringLiteral("Şeridi verilen sorguyla aç"),
                                QStringLiteral("sorgu"));
    QCommandLineOption evalOpt(QStringList{QStringLiteral("e"), QStringLiteral("eval")},
                               QStringLiteral("Arayüz açmadan tek sorguyu hesapla ve yazdır"),
                               QStringLiteral("sorgu"));
    QCommandLineOption offlineOpt(QStringList{QStringLiteral("offline")},
                                  QStringLiteral("Çevrimdışı mod (kur güncellemesi yapma)"));
    QCommandLineOption currencyOpt(QStringList{QStringLiteral("currency")},
                                   QStringLiteral("Varsayılan hedef para birimi (varsayılan: TRY)"),
                                   QStringLiteral("kod"),
                                   QStringLiteral("TRY"));

    parser.addOption(queryOpt);
    parser.addOption(evalOpt);
    parser.addOption(offlineOpt);
    parser.addOption(currencyOpt);
    parser.process(app);

    CurrencyProvider currency;
    currency.setOfflineOnly(parser.isSet(offlineOpt));

    ConversionEngine engine(&currency);
    engine.setDefaultCurrency(parser.value(currencyOpt));

    if (parser.isSet(evalOpt)) {
        const ConversionResult res = engine.evaluate(parser.value(evalOpt));
        QTextStream out(stdout);
        if (!res.ok) {
            QTextStream err(stderr);
            err << "Hata: " << res.errorMessage << "\n";
            return 1;
        }
        out << res.primary.displayText << "\n";
        for (const auto &alt : res.alternatives) {
            out << "  " << alt.displayText << "\n";
        }
        return 0;
    }

    currency.refreshIfStale();

    ConverterStrip strip(&engine);
    QObject::connect(&currency, &CurrencyProvider::ratesUpdated, &strip, &ConverterStrip::refreshCurrentQuery);

    if (parser.isSet(queryOpt)) {
        strip.setInitialQuery(parser.value(queryOpt));
    }
    strip.showCentered();

    return app.exec();
}
