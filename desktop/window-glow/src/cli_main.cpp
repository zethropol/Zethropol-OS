#include "WindowGlowController.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

using namespace zethropol::windowglow;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("zethropol-window-glow-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Zethropol OS Neon Lacivert Pencere Çevresi Işıklandırma Efekti CLI"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption statusOpt(QStringLiteral("status"), QStringLiteral("Mevcut ışıklandırma ayarlarını göster"));
    QCommandLineOption enableOpt(QStringLiteral("enable"), QStringLiteral("Efekti etkinleştir"));
    QCommandLineOption disableOpt(QStringLiteral("disable"), QStringLiteral("Efekti kapat"));
    QCommandLineOption modeOpt(QStringLiteral("mode"), QStringLiteral("Animasyon modu: static | breathe | flow"), QStringLiteral("mode"));
    QCommandLineOption intensityOpt(QStringLiteral("intensity"), QStringLiteral("Işık yoğunluğu (0.10 - 1.00)"), QStringLiteral("val"));
    QCommandLineOption thicknessOpt(QStringLiteral("thickness"), QStringLiteral("Kenar kalınlığı (1 - 12 px)"), QStringLiteral("px"));
    QCommandLineOption speedOpt(QStringLiteral("speed"), QStringLiteral("Animasyon hızı (0.25 - 3.00)"), QStringLiteral("val"));
    QCommandLineOption fullscreenOpt(QStringLiteral("fullscreen"), QStringLiteral("Tam ekran politikası: disable | dim | keep"), QStringLiteral("policy"));
    QCommandLineOption lowResOpt(QStringLiteral("low-resource"), QStringLiteral("Düşük kaynak modu: true | false"), QStringLiteral("bool"));
    QCommandLineOption colorOpt(QStringLiteral("color"), QStringLiteral("Ana kenar rengi (#RRGGBB)"), QStringLiteral("hex"));
    QCommandLineOption secondaryColorOpt(QStringLiteral("secondary-color"), QStringLiteral("İkincil parıltı rengi (#RRGGBB)"), QStringLiteral("hex"));
    QCommandLineOption accentColorOpt(QStringLiteral("accent-color"), QStringLiteral("Akış vurgu rengi (#RRGGBB)"), QStringLiteral("hex"));
    QCommandLineOption presetOpt(QStringLiteral("preset"), QStringLiteral("Hazır renk paleti: cyan | violet | emerald | crimson | amber | white"), QStringLiteral("name"));
    QCommandLineOption applyKwinOpt(QStringLiteral("apply-kwin"), QStringLiteral("Ayarları KWin 6 betiğine uygula"));
    QCommandLineOption dryRunOpt(QStringLiteral("dry-run"), QStringLiteral("KWin uygulamasını değişiklik yapmadan doğrula"));
    QCommandLineOption configDirOpt(QStringLiteral("config-dir"), QStringLiteral("Yapılandırma dizini"), QStringLiteral("dir"));
    QCommandLineOption jsonOpt(QStringLiteral("json"), QStringLiteral("JSON formatında çıktı üret"));

    parser.addOptions({
        statusOpt, enableOpt, disableOpt, modeOpt, intensityOpt, thicknessOpt,
        speedOpt, fullscreenOpt, lowResOpt, colorOpt, secondaryColorOpt, accentColorOpt,
        presetOpt, applyKwinOpt, dryRunOpt, configDirOpt, jsonOpt
    });
    parser.process(app);

    QTextStream out(stdout);
    QTextStream err(stderr);

    WindowGlowController ctrl(parser.value(configDirOpt));

    if (parser.isSet(enableOpt)) ctrl.setEnabled(true);
    if (parser.isSet(disableOpt)) ctrl.setEnabled(false);
    if (parser.isSet(modeOpt)) ctrl.setMode(parser.value(modeOpt));
    if (parser.isSet(intensityOpt)) {
        bool ok = false;
        const double v = parser.value(intensityOpt).toDouble(&ok);
        if (!ok) { err << "Hata: Geçersiz yoğunluk değeri.\n"; return 1; }
        ctrl.setIntensity(v);
    }
    if (parser.isSet(thicknessOpt)) {
        bool ok = false;
        const int px = parser.value(thicknessOpt).toInt(&ok);
        if (!ok) { err << "Hata: Geçersiz kalınlık değeri.\n"; return 1; }
        ctrl.setThicknessPx(px);
    }
    if (parser.isSet(speedOpt)) {
        bool ok = false;
        const double v = parser.value(speedOpt).toDouble(&ok);
        if (!ok) { err << "Hata: Geçersiz hız değeri.\n"; return 1; }
        ctrl.setSpeed(v);
    }
    if (parser.isSet(fullscreenOpt)) ctrl.setFullscreenPolicy(parser.value(fullscreenOpt));
    if (parser.isSet(lowResOpt)) {
        const QString v = parser.value(lowResOpt).trimmed().toLower();
        ctrl.setLowResourceMode(v == QStringLiteral("true") || v == QStringLiteral("1") || v == QStringLiteral("on"));
    }
    if (parser.isSet(presetOpt)) {
        if (!ctrl.applyColorPreset(parser.value(presetOpt))) {
            err << "Hata: " << ctrl.statusBanner() << "\n";
            return 1;
        }
    }
    if (parser.isSet(colorOpt)) {
        if (!ctrl.setPrimaryColor(parser.value(colorOpt))) {
            err << "Hata: " << ctrl.statusBanner() << "\n";
            return 1;
        }
    }
    if (parser.isSet(secondaryColorOpt)) {
        if (!ctrl.setSecondaryColor(parser.value(secondaryColorOpt))) {
            err << "Hata: " << ctrl.statusBanner() << "\n";
            return 1;
        }
    }
    if (parser.isSet(accentColorOpt)) {
        if (!ctrl.setAccentColor(parser.value(accentColorOpt))) {
            err << "Hata: " << ctrl.statusBanner() << "\n";
            return 1;
        }
    }
    if (parser.isSet(applyKwinOpt)) {
        if (!ctrl.applyToKWin(parser.isSet(dryRunOpt)) && !parser.isSet(dryRunOpt)) {
            err << "Uyarı: " << ctrl.statusBanner() << "\n";
        }
    }

    if (parser.isSet(jsonOpt)) {
        out << QJsonDocument(QJsonObject{
                   {QStringLiteral("config"), ctrl.config().toJson()},
                   {QStringLiteral("configFile"), ctrl.configFilePath()},
                   {QStringLiteral("statusBanner"), ctrl.statusBanner()}
               }).toJson(QJsonDocument::Indented);
        return 0;
    }

    out << "Zethropol Pencere Çevresi Işıklandırma\n"
        << "  Durum       : " << (ctrl.enabled() ? "ETKİN" : "PASİF") << "\n"
        << "  Mod         : " << ctrl.mode() << " | Hız: " << QString::number(ctrl.speed(), 'f', 2) << "x\n"
        << "  Yoğunluk    : " << qRound(ctrl.intensity() * 100.0) << "% | Kalınlık: " << ctrl.thicknessPx() << " px\n"
        << "  Tam Ekran   : " << ctrl.fullscreenPolicy() << " | Düşük Kaynak: " << (ctrl.lowResourceMode() ? "Açık" : "Kapalı") << "\n"
        << "  Ana Renk    : " << ctrl.primaryColor() << "\n"
        << "  İkincil Renk: " << ctrl.secondaryColor() << " | Vurgu: " << ctrl.accentColor() << "\n"
        << "  Dosya       : " << ctrl.configFilePath() << "\n";
    return 0;
}
