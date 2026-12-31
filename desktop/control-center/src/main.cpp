#include <QGuiApplication>
#include <QIcon>
#include <QPalette>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QCoreApplication>

#include "HardwareServiceClient.h"
#include "UpdateScanner.h"
#include "UpdateInstaller.h"
#include "RecoveryService.h"
#include "SecurityService.h"
#include "ServiceService.h"
#include "ApplicationService.h"
#include "ProcessService.h"
#include "NotificationService.h"
#include "CompatibilityManager.h"
#include "PerformanceClient.h"
#include "VaultServiceClient.h"
#include "ZciDaemonClient.h"
#include "DesktopIconProvider.h"
#include "core/zethropol_power_client.h"
#include "core/zethropol_monitoring_client.h"

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME")
        && qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(QLatin1Char(':')).contains(
            QStringLiteral("KDE"), Qt::CaseInsensitive)) {
        qputenv("QT_QPA_PLATFORMTHEME", QByteArrayLiteral("kde"));
    }
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Zethropol"));
    app.setOrganizationDomain(QStringLiteral("zethropol.org"));
    app.setApplicationName(QStringLiteral("Zethropol Control Center"));
    app.setDesktopFileName(QStringLiteral("zethropol-control-center"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-control-center-256.png")));

    // Zethropol Neon Navy global palette (applied consistently across all tabs and dialogs)
    QPalette zethropolPalette;
    zethropolPalette.setColor(QPalette::Window, QColor(QStringLiteral("#050818")));
    zethropolPalette.setColor(QPalette::WindowText, QColor(QStringLiteral("#FFFFFF")));
    zethropolPalette.setColor(QPalette::Base, QColor(QStringLiteral("#050818")));
    zethropolPalette.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#0A1030")));
    zethropolPalette.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#0A1030")));
    zethropolPalette.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#FFFFFF")));
    zethropolPalette.setColor(QPalette::Text, QColor(QStringLiteral("#FFFFFF")));
    zethropolPalette.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#B8D8FF")));
    zethropolPalette.setColor(QPalette::Button, QColor(QStringLiteral("#0A1030")));
    zethropolPalette.setColor(QPalette::ButtonText, QColor(QStringLiteral("#FFFFFF")));
    zethropolPalette.setColor(QPalette::BrightText, QColor(QStringLiteral("#00E5FF")));
    zethropolPalette.setColor(QPalette::Light, QColor(QStringLiteral("#182963")));
    zethropolPalette.setColor(QPalette::Midlight, QColor(QStringLiteral("#131F4F")));
    zethropolPalette.setColor(QPalette::Mid, QColor(QStringLiteral("#1F3370")));
    zethropolPalette.setColor(QPalette::Dark, QColor(QStringLiteral("#030510")));
    zethropolPalette.setColor(QPalette::Shadow, QColor(QStringLiteral("#02040C")));
    zethropolPalette.setColor(QPalette::Highlight, QColor(QStringLiteral("#2979FF")));
    zethropolPalette.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#FFFFFF")));
    zethropolPalette.setColor(QPalette::Link, QColor(QStringLiteral("#00E5FF")));
    zethropolPalette.setColor(QPalette::LinkVisited, QColor(QStringLiteral("#7C4DFF")));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    zethropolPalette.setColor(QPalette::Accent, QColor(QStringLiteral("#00E5FF")));
#endif
    app.setPalette(zethropolPalette);

    HardwareServiceClient hardwareServiceClient;
    UpdateScanner updateScanner;
    UpdateInstaller updateInstaller(&updateScanner);
    RecoveryService recoveryService;
    SecurityService securityService;
    ServiceService serviceService;
    ApplicationService applicationService;
    ProcessService processService;
    NotificationService notificationService;
    ZethropolPowerClient powerClient;
    ZethropolMonitoringClient monitoringClient;
    CompatibilityManager compatibilityManager;
    PerformanceClient performanceClient;
    VaultServiceClient vaultServiceClient;
    ZciDaemonClient zciDaemonClient;
    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("appicon"), new DesktopIconProvider());
    engine.rootContext()->setContextProperty(QStringLiteral("HardwareBridge"), &hardwareServiceClient);
    engine.rootContext()->setContextProperty(QStringLiteral("UpdateBridge"), &updateScanner);
    engine.rootContext()->setContextProperty(QStringLiteral("UpdateInstallBridge"), &updateInstaller);
    engine.rootContext()->setContextProperty(QStringLiteral("RecoveryBridge"), &recoveryService);
    engine.rootContext()->setContextProperty(QStringLiteral("SecurityBridge"), &securityService);
    engine.rootContext()->setContextProperty(QStringLiteral("ServiceBridge"), &serviceService);
    engine.rootContext()->setContextProperty(QStringLiteral("ApplicationBridge"), &applicationService);
    engine.rootContext()->setContextProperty(QStringLiteral("ProcessBridge"), &processService);
    engine.rootContext()->setContextProperty(QStringLiteral("NotificationBridge"), &notificationService);
    engine.rootContext()->setContextProperty(QStringLiteral("PowerBridge"), &powerClient);
    engine.rootContext()->setContextProperty(QStringLiteral("MonitoringBridge"), &monitoringClient);
    engine.rootContext()->setContextProperty(QStringLiteral("CompatibilityBridge"), &compatibilityManager);
    engine.rootContext()->setContextProperty(QStringLiteral("PerformanceBridge"), &performanceClient);
    engine.rootContext()->setContextProperty(QStringLiteral("VaultBridge"), &vaultServiceClient);
    engine.rootContext()->setContextProperty(QStringLiteral("ZciDaemonBridge"), &zciDaemonClient);

    const QUrl url(QStringLiteral("qrc:/Zethropol/ControlCenter/qml/Main.qml"));

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.load(url);

    return app.exec();
}
