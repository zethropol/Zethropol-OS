#pragma once

#include "tray/ITrayAdapter.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QHash>
#include <QVariantMap>

namespace zethropol::devicecenter {

// Standard com.canonical.dbusmenu marshalled structs:
// Layout item: (ia{sv}av)
struct DBusMenuLayoutItem {
    int id = 0;
    QVariantMap properties;
    QList<QDBusVariant> children;
};

// Property item: (ia{sv})
struct DBusMenuPropertyItem {
    int id = 0;
    QVariantMap properties;
};

using DBusMenuPropertyList = QList<DBusMenuPropertyItem>;

class StatusNotifierItemDBusObject;
class DBusMenuObject;

class StatusNotifierItemAdapter : public ITrayAdapter {
    Q_OBJECT
public:
    explicit StatusNotifierItemAdapter(QObject *parent = nullptr);
    ~StatusNotifierItemAdapter() override;

    bool initialize() override;
    void shutdown() override;

    [[nodiscard]] bool isAvailable() const override { return m_busConnected; }
    [[nodiscard]] bool isRegistered() const override { return m_registered; }
    [[nodiscard]] QString backendName() const override { return QStringLiteral("status_notifier_item"); }
    [[nodiscard]] QString serviceName() const { return m_serviceName; }

    void updateState(const TrayStateSnapshot &state) override;
    void updateMenu(const QList<TrayMenuItem> &items) override;

    // Testable helpers to inspect the exact com.canonical.dbusmenu layout tree & D-Bus introspection XML
    [[nodiscard]] DBusMenuLayoutItem buildDBusMenuLayout() const;
    [[nodiscard]] static QString dbusMenuIntrospectionXml();

private:
    bool registerWithWatcher();

    QString m_serviceName;
    bool m_busConnected = false;
    bool m_registered = false;
    TrayStateSnapshot m_state;
    QList<TrayMenuItem> m_menuItems;

    StatusNotifierItemDBusObject *m_sniObject = nullptr;
    DBusMenuObject *m_menuObject = nullptr;
    QDBusServiceWatcher *m_watcher = nullptr;
};

} // namespace zethropol::devicecenter

Q_DECLARE_METATYPE(zethropol::devicecenter::DBusMenuLayoutItem)
Q_DECLARE_METATYPE(zethropol::devicecenter::DBusMenuPropertyItem)
Q_DECLARE_METATYPE(zethropol::devicecenter::DBusMenuPropertyList)
