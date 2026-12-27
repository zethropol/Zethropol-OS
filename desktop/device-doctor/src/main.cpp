#include "DeviceDoctorEngine.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol DeviceDoctor"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-device-doctor.png")));

    DeviceDoctorEngine doctor;
    doctor.runFullScan();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("DeviceDoctor"), &doctor);
    engine.load(QUrl(QStringLiteral("qrc:/Zethropol/DeviceDoctor/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}
