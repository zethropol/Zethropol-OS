#include "ScalingStore.h"
#include "WidgetScalingTypes.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <algorithm>

using namespace zethropol::scaling;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("zethropol-widget-scaling-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Zethropol OS Dinamik Konteyner Tabanlı Widget ve Yazı Ölçekleme CLI (0.40 - 1.50)"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption statusOpt(QStringLiteral("status"), QStringLiteral("Mevcut ölçekleme ayarını ve konteyner metriklerini göster"));
    QCommandLineOption setScaleOpt(QStringLiteral("set-scale"), QStringLiteral("Genel ölçek çarpanını ayarla (0.40 - 1.50)"), QStringLiteral("factor"));
    QCommandLineOption setTextScaleOpt(QStringLiteral("set-text-scale"), QStringLiteral("Yazı/ölçek çarpanını ayarla (0.40 - 1.50)"), QStringLiteral("factor"));
    QCommandLineOption autoFitOpt(QStringLiteral("auto-fit"), QStringLiteral("Otomatik konteyner uyumu: true | false"), QStringLiteral("bool"));
    QCommandLineOption sizeOpt(QStringLiteral("size"), QStringLiteral("Hedef konteyner boyutu (ör. 260x200, 520x400, 780x580)"), QStringLiteral("WxH"), QStringLiteral("520x400"));
    QCommandLineOption widgetOpt(QStringLiteral("widget"), QStringLiteral("Belirli widget metriklerini göster: todo | notes | quick-launch | quick-access"), QStringLiteral("id"));
    QCommandLineOption configDirOpt(QStringLiteral("config-dir"), QStringLiteral("Yapılandırma dizini"), QStringLiteral("dir"));
    QCommandLineOption jsonOpt(QStringLiteral("json"), QStringLiteral("JSON formatında çıktı ver"));

    parser.addOptions({statusOpt, setScaleOpt, setTextScaleOpt, autoFitOpt, sizeOpt, widgetOpt, configDirOpt, jsonOpt});
    parser.process(app);

    QTextStream out(stdout);
    QTextStream err(stderr);

    ScalingStore store(parser.value(configDirOpt));
    ScalingConfig cfg;
    QString loadErr;
    if (!store.load(&cfg, &loadErr)) {
        err << "Uyarı: " << loadErr << "\n";
    }

    bool modified = false;
    if (parser.isSet(setScaleOpt)) {
        bool ok = false;
        const double val = parser.value(setScaleOpt).toDouble(&ok);
        if (!ok) {
            err << "Hata: Geçersiz genel ölçek çarpanı.\n";
            return 1;
        }
        cfg.userScaleMultiplier = std::clamp(val, 0.40, 1.50);
        modified = true;
    }
    if (parser.isSet(setTextScaleOpt)) {
        bool ok = false;
        const double val = parser.value(setTextScaleOpt).toDouble(&ok);
        if (!ok) {
            err << "Hata: Geçersiz yazı ölçek çarpanı.\n";
            return 1;
        }
        cfg.textScale = std::clamp(val, 0.40, 1.50);
        modified = true;
    }
    if (parser.isSet(autoFitOpt)) {
        const QString v = parser.value(autoFitOpt).trimmed().toLower();
        cfg.autoFit = (v == QStringLiteral("true") || v == QStringLiteral("1") || v == QStringLiteral("on"));
        modified = true;
    }
    if (modified) {
        QString saveErr;
        if (!store.save(cfg, &saveErr)) {
            err << "Hata: " << saveErr << "\n";
            return 1;
        }
    }

    int boxW = 520;
    int boxH = 400;
    const QStringList dims = parser.value(sizeOpt).toLower().split(QLatin1Char('x'));
    if (dims.size() == 2) {
        bool okW = false;
        bool okH = false;
        const int w = dims[0].toInt(&okW);
        const int h = dims[1].toInt(&okH);
        if (okW && okH && w >= 140 && h >= 120) {
            boxW = w;
            boxH = h;
        }
    }

    const QStringList targets = parser.isSet(widgetOpt)
        ? QStringList{parser.value(widgetOpt)}
        : QStringList{QStringLiteral("todo"), QStringLiteral("notes"),
                      QStringLiteral("quick-launch"), QStringLiteral("quick-access")};

    if (parser.isSet(jsonOpt)) {
        QJsonArray arr;
        for (const QString &t : targets) {
            arr.append(computeDynamicMetrics(t, boxW, boxH, cfg).toJson());
        }
        out << QJsonDocument(QJsonObject{
                   {QStringLiteral("config"), cfg.toJson()},
                   {QStringLiteral("configFile"), store.configFilePath()},
                   {QStringLiteral("containerSize"), QStringLiteral("%1x%2").arg(boxW).arg(boxH)},
                   {QStringLiteral("widgets"), arr}
               }).toJson(QJsonDocument::Indented);
        return 0;
    }

    out << "Zethropol Dinamik Widget Ölçekleme (Konteyner: " << boxW << "x" << boxH << " px)\n"
        << "  Otomatik Uyum: " << (cfg.autoFit ? "Açık" : "Kapalı")
        << " | Genel Ölçek: " << qRound(cfg.userScaleMultiplier * 100.0) << "%"
        << " | Yazı Ölçeği: " << qRound(cfg.textScale * 100.0) << "%\n"
        << "  Dosya        : " << store.configFilePath() << "\n";

    for (const QString &t : targets) {
        const WidgetMetrics m = computeDynamicMetrics(t, boxW, boxH, cfg);
        out << "  - " << m.widgetId
            << ": ölçek=" << QString::number(m.effectiveScale, 'f', 2) << "x"
            << " | yazıÖlçek=" << QString::number(m.effectiveTextScale, 'f', 2) << "x"
            << " | iç=" << m.contentWidth << "x" << m.contentHeight
            << " | pad=" << m.cardPadding << " spacing=" << m.itemSpacing
            << " | font=" << m.headerFontSize << "/" << m.bodyFontSize
            << " | ikon=" << m.iconSize << "\n";
    }
    return 0;
}
