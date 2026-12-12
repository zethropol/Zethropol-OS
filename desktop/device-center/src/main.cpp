#include "agent/AgentConnectionAdapter.h"
#include "agent/AgentIdentityStore.h"
#include "agent/AgentTlsServer.h"
#include "core/DeviceRegistry.h"
#include "transports/AdbAdapter.h"
#include "transports/ConnectionManager.h"
#include "transports/IOSDiscoveryAdapter.h"
#include "transports/KdeConnectAdapter.h"
#include "transports/TailscaleAdapter.h"
#include "tray/NullTrayAdapter.h"
#include "tray/StatusNotifierItemAdapter.h"
#include "tray/TrayController.h"
#include "ui/DeviceCenterController.h"
#include "ui/QrCodeImageProvider.h"

#include <QDir>
#include <QGuiApplication>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

using namespace zethropol::devicecenter;

int main(int argc, char *argv[])
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("zethropol-device-center"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    // Stage 2.4.11: Single-instance protection to prevent duplicate processes and port 48921 conflicts
    QLockFile instanceLock(QDir::tempPath() + QStringLiteral("/zethropol-device-center.lock"));
    instanceLock.setStaleLockTime(0);
    if (!instanceLock.tryLock(100)) {
        qWarning("Zethropol Device Center is already running; exiting duplicate instance cleanly.");
        return 0;
    }

    DeviceRegistry registry;
    registry.reload();

    ConnectionManager connectionManager(&registry);
    KdeConnectAdapter kdeAdapter(nullptr, &connectionManager);
    TailscaleAdapter tsAdapter(nullptr, &connectionManager);
    AdbAdapter adbAdapter(nullptr, &connectionManager);
    IOSDiscoveryAdapter iosAdapter(nullptr, &connectionManager);
    connectionManager.registerAdapter(&kdeAdapter);
    connectionManager.registerAdapter(&tsAdapter);
    connectionManager.registerAdapter(&adbAdapter);
    connectionManager.registerAdapter(&iosAdapter);

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &connectionManager,
                     &ConnectionManager::cancelAll);

    // Stage 2.4.11: Strict deterministic port 48921/TCP (no silent fallback to random ephemeral port)
    agent::AgentIdentityStore agentIdentityStore;
    agent::AgentTlsServer agentTlsServer(&app);
    QString agentServerStartupError;
    if (agentIdentityStore.ensureOrLoad().isOk()) {
        if (!agentTlsServer.startListening(QHostAddress::AnyIPv4,
                                           agent::AgentTlsServer::kDefaultAgentPort,
                                           QStringLiteral("zethropol-device-center"),
                                           agentIdentityStore.baseDirectory())) {
            agentServerStartupError = QStringLiteral(
                "Android Agent TLS sunucusu %1/TCP portunu dinleyemedi (port başka bir süreç tarafından kullanılıyor olabilir).")
                .arg(agent::AgentTlsServer::kDefaultAgentPort);
        }
    } else {
        agentServerStartupError = QStringLiteral("Android Agent kalıcı P-256 kimlik anahtarı yüklenemedi.");
    }
    agent::AgentConnectionAdapter agentConnectionAdapter(&agentTlsServer, &app);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &agentTlsServer,
                     &agent::AgentTlsServer::stop);

    DeviceCenterController controller(&registry, &connectionManager);
    if (agentServerStartupError.isEmpty()) {
        controller.attachAgentServer(&agentIdentityStore, &agentTlsServer);
    } else {
        controller.reportAgentServerError(agentServerStartupError);
    }

    const QString platform = qEnvironmentVariable("QT_QPA_PLATFORM").trimmed().toLower();
    ITrayAdapter *trayAdapter = (platform == QLatin1String("offscreen") || platform == QLatin1String("minimal"))
        ? static_cast<ITrayAdapter *>(new NullTrayAdapter(&app))
        : static_cast<ITrayAdapter *>(new StatusNotifierItemAdapter(&app));
    TrayController trayController(&controller, &registry, &connectionManager, trayAdapter, QString(), &app);
    trayController.initialize();

    QObject::connect(&trayController, &TrayController::fullQuitReady, &app, &QCoreApplication::quit);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &trayController, &TrayController::shutdown);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("qr"), new QrCodeImageProvider());
    engine.rootContext()->setContextProperty(QStringLiteral("deviceController"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("trayController"), &trayController);
    engine.loadFromModule(QStringLiteral("Zethropol.DeviceCenter"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    controller.refreshRegisteredKdeConnectOnStartup();
    return app.exec();
}
