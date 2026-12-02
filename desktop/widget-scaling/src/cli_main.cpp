#include "ScalingStore.h"
#include "WidgetScalingTypes.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

using namespace zethropol::scaling;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("zethropol-widget-scaling-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Zethropol OS Merkezi Widget Ölçekleme ve 1366x768 Kompakt Yerleşim CLI"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption statusOpt(QStringLiteral("status"), QStringLiteral("Mevcut ölçekleme profilini ve sınırları göster"));
    QCommandLineOption setProfileOpt(QStringLiteral("set-profile"), QStringLiteral("Profili ayarla: auto | compact | standard"), QStringLiteral("profile"));
    QCommandLineOption simulateOpt(QStringLiteral("simulate"), QStringLiteral("Ekran çözünürlüğü simülasyonu (ör. 1366x768)"), QStringLiteral("WxH"), QStringLiteral("1366x768"));
    QCommandLineOption widgetOpt(QStringLiteral("widget"), QStringLiteral("Belirli widget metriklerini göster: todo | notes | quick-launch | quick-access"), QStringLiteral("id"));
    QCommandLineOption configDirOpt(QStringLiteral("config-dir"), QStringLiteral("Yapılandırma dizini"), QStringLiteral("dir"));
    QCommandLineOption jsonOpt(QStringLiteral("json"), QStringLiteral("JSON formatında çıktı ver"));

    parser.addOptions({statusOpt, setProfileOpt, simulateOpt, widgetOpt, configDirOpt, jsonOpt});
    parser.process(app);

    QTextStream out(stdout);
    QTextStream err(stderr);

    ScalingStore store(parser.value(configDirOpt));
    ScalingConfig cfg;
    QString loadErr;
    if (!store.load(&cfg, &loadErr)) {
        err << "Uyarı: " << loadErr << "\n";
    }

    if (parser.isSet(setProfileOpt)) {
        cfg.profile = profileFromString(parser.value(setProfileOpt));
        QString saveErr;
        if (!store.save(cfg, &saveErr)) {
            err << "Hata: " << saveErr << "\n";
            return 1;
        }
    }

    int simW = 1366;
    int simH = 768;
    const QStringList dims = parser.value(simulateOpt).toLower().split(QLatin1Char('x'));
    if (dims.size() == 2) {
        bool okW = false;
        bool okH = false;
        const int w = dims[0].toInt(&okW);
        const int h = dims[1].toInt(&okH);
        if (okW && okH && w >= 320 && h >= 240) {
            simW = w;
            simH = h;
        }
    }

    const QStringList targets = parser.isSet(widgetOpt)
        ? QStringList{parser.value(widgetOpt)}
        : QStringList{QStringLiteral("todo"), QStringLiteral("notes"),
                      QStringLiteral("quick-launch"), QStringLiteral("quick-access")};

    if (parser.isSet(jsonOpt)) {
        QJsonArray arr;
        for (const QString &t : targets) {
            arr.append(computeWidgetMetrics(t, simW, simH, cfg).toJson());
        }
        out << QJsonDocument(QJsonObject{
                   {QStringLiteral("config"), cfg.toJson()},
                   {QStringLiteral("configFile"), store.configFilePath()},
                   {QStringLiteral("simulatedScreen"), QStringLiteral("%1x%2").arg(simW).arg(simH)},
                   {QStringLiteral("widgets"), arr}
               }).toJson(QJsonDocument::Indented);
        return 0;
    }

    out << "Zethropol Widget Scaling (" << simW << "x" << simH << ")\n"
        << "  Profil       : " << profileToString(cfg.profile)
        << " (etkin: " << profileToString(resolveEffectiveProfile(cfg.profile, simW, simH, cfg.compactWidthThreshold, cfg.compactHeightThreshold)) << ")\n"
        << "  Panel Boşluğu: " << cfg.panelReservePx << " px\n"
        << "  Dosya        : " << store.configFilePath() << "\n";

    for (const QString &t : targets) {
        const WidgetMetrics m = computeWidgetMetrics(t, simW, simH, cfg);
        out << "  - " << m.widgetId << ": min=" << m.minWidth << "x" << m.minHeight
            << " | pref=" << m.preferredWidth << "x" << m.preferredHeight
            << " | max=" << m.maxWidth << "x" << m.maxHeight
            << " | pad=" << m.cardPadding << " spacing=" << m.itemSpacing
            << " font=" << m.headerFontSize << "/" << m.bodyFontSize << "\n";
    }
    return 0;
}
