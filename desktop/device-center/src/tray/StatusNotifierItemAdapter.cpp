#include "tray/StatusNotifierItemAdapter.h"

#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QMetaClassInfo>

namespace zethropol::devicecenter {

QDBusArgument &operator<<(QDBusArgument &arg, const DBusMenuLayoutItem &item)
{
    arg.beginStructure();
    arg << item.id << item.properties << item.children;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, DBusMenuLayoutItem &item)
{
    arg.beginStructure();
    arg >> item.id >> item.properties >> item.children;
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const DBusMenuPropertyItem &item)
{
    arg.beginStructure();
    arg << item.id << item.properties;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, DBusMenuPropertyItem &item)
{
    arg.beginStructure();
    arg >> item.id >> item.properties;
    arg.endStructure();
    return arg;
}

namespace {

void registerDBusMenuMetaTypes()
{
    static bool registered = false;
    if (registered) return;
    qDBusRegisterMetaType<DBusMenuLayoutItem>();
    qDBusRegisterMetaType<DBusMenuPropertyItem>();
    qDBusRegisterMetaType<DBusMenuPropertyList>();
    registered = true;
}

QVariantMap propertiesForMenuItem(const TrayMenuItem &item)
{
    QVariantMap props;
    if (item.separator) {
        props.insert(QStringLiteral("type"), QStringLiteral("separator"));
        props.insert(QStringLiteral("visible"), true);
        return props;
    }
    props.insert(QStringLiteral("type"), QStringLiteral("standard"));
    props.insert(QStringLiteral("label"), item.label);
    props.insert(QStringLiteral("enabled"), item.enabled);
    props.insert(QStringLiteral("visible"), true);
    if (item.checkable) {
        props.insert(QStringLiteral("toggle-type"), QStringLiteral("radio"));
        props.insert(QStringLiteral("toggle-state"), item.checked ? 1 : 0);
    }
    return props;
}

} // namespace

class StatusNotifierItemDBusObject : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.StatusNotifierItem")
    Q_PROPERTY(QString Category READ category)
    Q_PROPERTY(QString Id READ id)
    Q_PROPERTY(QString Title READ title)
    Q_PROPERTY(QString Status READ status)
    Q_PROPERTY(QString IconName READ iconName)
    Q_PROPERTY(QString OverlayIconName READ overlayIconName)
    Q_PROPERTY(bool ItemIsMenu READ itemIsMenu)
    Q_PROPERTY(QDBusObjectPath Menu READ menu)

public:
    explicit StatusNotifierItemDBusObject(QObject *parent = nullptr) : QObject(parent) {}

    [[nodiscard]] QString category() const { return QStringLiteral("ApplicationStatus"); }
    [[nodiscard]] QString id() const { return QStringLiteral("zethropol-device-center"); }
    [[nodiscard]] QString title() const { return m_state.title; }
    [[nodiscard]] QString status() const
    {
        if (m_state.hasCritical) return QStringLiteral("NeedsAttention");
        return QStringLiteral("Active");
    }
    [[nodiscard]] QString iconName() const { return m_state.iconName; }
    [[nodiscard]] QString overlayIconName() const
    {
        switch (m_state.visualStatus) {
        case TrayVisualStatus::Critical: return QStringLiteral("dialog-error");
        case TrayVisualStatus::Error: return QStringLiteral("dialog-warning");
        case TrayVisualStatus::ActiveTransfer: return QStringLiteral("emblem-synchronizing");
        case TrayVisualStatus::Unread: return QStringLiteral("emblem-important");
        case TrayVisualStatus::Normal: return {};
        }
        return {};
    }
    [[nodiscard]] bool itemIsMenu() const { return false; }
    [[nodiscard]] QDBusObjectPath menu() const { return QDBusObjectPath(QStringLiteral("/MenuBar")); }

    void applyState(const TrayStateSnapshot &state)
    {
        const bool titleChanged = (m_state.title != state.title);
        const bool iconChanged = (m_state.iconName != state.iconName);
        const bool overlayChanged = (m_state.visualStatus != state.visualStatus);
        const bool statusChanged = (m_state.hasCritical != state.hasCritical);
        m_state = state;
        if (titleChanged) emit NewTitle();
        if (iconChanged) emit NewIcon();
        if (overlayChanged) emit NewOverlayIcon();
        if (statusChanged) emit NewStatus(status());
        emit NewToolTip();
    }

public slots:
    void Activate(int /*x*/, int /*y*/) { emit activateCalled(); }
    void SecondaryActivate(int /*x*/, int /*y*/) { emit activateCalled(); }
    void ContextMenu(int /*x*/, int /*y*/) {}
    void Scroll(int /*delta*/, const QString & /*orientation*/) {}

signals:
    void NewTitle();
    void NewIcon();
    void NewOverlayIcon();
    void NewStatus(const QString &status);
    void NewToolTip();
    void activateCalled();

private:
    TrayStateSnapshot m_state;
};

class DBusMenuObject : public QObject {
    Q_OBJECT
public:
    explicit DBusMenuObject(QObject *parent = nullptr) : QObject(parent)
    {
        registerDBusMenuMetaTypes();
    }

    [[nodiscard]] uint revision() const { return m_revision; }

    void setItems(const QList<TrayMenuItem> &items)
    {
        m_items = items;
        m_idToAction.clear();
        m_idToProps.clear();

        int nextId = 1;
        QString prevSection;
        m_flatEntries.clear();

        for (const auto &item : m_items) {
            if (!prevSection.isEmpty() && !item.section.isEmpty() && item.section != prevSection) {
                TrayMenuItem sep;
                sep.separator = true;
                const int sepId = nextId++;
                m_idToProps.insert(sepId, propertiesForMenuItem(sep));
                m_flatEntries.append({sepId, sep});
            }
            const int id = nextId++;
            m_idToAction.insert(id, item.id);
            m_idToProps.insert(id, propertiesForMenuItem(item));
            m_flatEntries.append({id, item});
            if (!item.section.isEmpty()) {
                prevSection = item.section;
            }
        }

        ++m_revision;
        emit layoutChanged(m_revision, 0);
    }

    [[nodiscard]] DBusMenuLayoutItem buildRootLayout() const
    {
        DBusMenuLayoutItem root;
        root.id = 0;
        root.properties.insert(QStringLiteral("children-display"), QStringLiteral("submenu"));
        for (const auto &entry : m_flatEntries) {
            DBusMenuLayoutItem child;
            child.id = entry.first;
            child.properties = m_idToProps.value(entry.first);
            root.children.append(QDBusVariant(QVariant::fromValue(child)));
        }
        return root;
    }

    [[nodiscard]] QVariantMap propsFor(int id) const { return m_idToProps.value(id); }
    [[nodiscard]] bool hasPropsFor(int id) const { return m_idToProps.contains(id); }

    void triggerEvent(int id, const QString &eventId)
    {
        if (eventId == QLatin1String("clicked") && m_idToAction.contains(id)) {
            emit itemTriggered(m_idToAction.value(id));
        }
    }

signals:
    void layoutChanged(uint revision, int parent);
    void itemTriggered(const QString &actionId);

private:
    uint m_revision = 1;
    QList<TrayMenuItem> m_items;
    QList<QPair<int, TrayMenuItem>> m_flatEntries;
    QHash<int, QString> m_idToAction;
    QHash<int, QVariantMap> m_idToProps;
};

class DBusMenuAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.canonical.dbusmenu")
    Q_CLASSINFO("D-Bus Introspection",
        "<interface name=\"com.canonical.dbusmenu\">\n"
        "  <property name=\"Version\" type=\"u\" access=\"read\"/>\n"
        "  <property name=\"Status\" type=\"s\" access=\"read\"/>\n"
        "  <property name=\"TextDirection\" type=\"s\" access=\"read\"/>\n"
        "  <method name=\"GetLayout\">\n"
        "    <arg name=\"parentId\" type=\"i\" direction=\"in\"/>\n"
        "    <arg name=\"recursionDepth\" type=\"i\" direction=\"in\"/>\n"
        "    <arg name=\"propertyNames\" type=\"as\" direction=\"in\"/>\n"
        "    <arg name=\"revision\" type=\"u\" direction=\"out\"/>\n"
        "    <arg name=\"layout\" type=\"(ia{sv}av)\" direction=\"out\"/>\n"
        "    <annotation name=\"org.qtproject.QtDBus.QtTypeName.Out1\" value=\"zethropol::devicecenter::DBusMenuLayoutItem\"/>\n"
        "  </method>\n"
        "  <method name=\"GetGroupProperties\">\n"
        "    <arg name=\"ids\" type=\"ai\" direction=\"in\"/>\n"
        "    <arg name=\"propertyNames\" type=\"as\" direction=\"in\"/>\n"
        "    <arg name=\"properties\" type=\"a(ia{sv})\" direction=\"out\"/>\n"
        "    <annotation name=\"org.qtproject.QtDBus.QtTypeName.In0\" value=\"QList&lt;int&gt;\"/>\n"
        "    <annotation name=\"org.qtproject.QtDBus.QtTypeName.Out0\" value=\"zethropol::devicecenter::DBusMenuPropertyList\"/>\n"
        "  </method>\n"
        "  <method name=\"GetProperty\">\n"
        "    <arg name=\"id\" type=\"i\" direction=\"in\"/>\n"
        "    <arg name=\"name\" type=\"s\" direction=\"in\"/>\n"
        "    <arg name=\"value\" type=\"v\" direction=\"out\"/>\n"
        "  </method>\n"
        "  <method name=\"Event\">\n"
        "    <arg name=\"id\" type=\"i\" direction=\"in\"/>\n"
        "    <arg name=\"eventId\" type=\"s\" direction=\"in\"/>\n"
        "    <arg name=\"data\" type=\"v\" direction=\"in\"/>\n"
        "    <arg name=\"timestamp\" type=\"u\" direction=\"in\"/>\n"
        "  </method>\n"
        "  <method name=\"AboutToShow\">\n"
        "    <arg name=\"id\" type=\"i\" direction=\"in\"/>\n"
        "    <arg name=\"needUpdate\" type=\"b\" direction=\"out\"/>\n"
        "  </method>\n"
        "  <signal name=\"LayoutUpdated\">\n"
        "    <arg name=\"revision\" type=\"u\"/>\n"
        "    <arg name=\"parent\" type=\"i\"/>\n"
        "  </signal>\n"
        "  <signal name=\"ItemsPropertiesUpdated\">\n"
        "    <arg name=\"updatedProps\" type=\"a(ia{sv})\"/>\n"
        "    <arg name=\"removedProps\" type=\"ai\"/>\n"
        "    <annotation name=\"org.qtproject.QtDBus.QtTypeName.Out0\" value=\"zethropol::devicecenter::DBusMenuPropertyList\"/>\n"
        "    <annotation name=\"org.qtproject.QtDBus.QtTypeName.Out1\" value=\"QList&lt;int&gt;\"/>\n"
        "  </signal>\n"
        "</interface>\n")
    Q_PROPERTY(uint Version READ version)
    Q_PROPERTY(QString Status READ status)
    Q_PROPERTY(QString TextDirection READ textDirection)

public:
    explicit DBusMenuAdaptor(DBusMenuObject *parent)
        : QDBusAbstractAdaptor(parent)
        , m_menu(parent)
    {
        connect(m_menu, &DBusMenuObject::layoutChanged, this, &DBusMenuAdaptor::LayoutUpdated);
    }

    [[nodiscard]] uint version() const { return 3; }
    [[nodiscard]] QString status() const { return QStringLiteral("normal"); }
    [[nodiscard]] QString textDirection() const { return QStringLiteral("ltr"); }

public slots:
    uint GetLayout(int parentId,
                   int /*recursionDepth*/,
                   const QStringList & /*propertyNames*/,
                   zethropol::devicecenter::DBusMenuLayoutItem &layout)
    {
        if (parentId == 0) {
            layout = m_menu->buildRootLayout();
        } else {
            layout.id = parentId;
            layout.properties = m_menu->propsFor(parentId);
        }
        return m_menu->revision();
    }

    zethropol::devicecenter::DBusMenuPropertyList GetGroupProperties(const QList<int> &ids,
                                                                     const QStringList & /*propertyNames*/)
    {
        DBusMenuPropertyList out;
        for (int id : ids) {
            if (m_menu->hasPropsFor(id)) {
                out.append(DBusMenuPropertyItem{id, m_menu->propsFor(id)});
            }
        }
        return out;
    }

    QDBusVariant GetProperty(int id, const QString &name)
    {
        return QDBusVariant(m_menu->propsFor(id).value(name));
    }

    void Event(int id, const QString &eventId, const QDBusVariant & /*data*/, uint /*timestamp*/)
    {
        m_menu->triggerEvent(id, eventId);
    }

    bool AboutToShow(int /*id*/) { return false; }

signals:
    void LayoutUpdated(uint revision, int parent);
    void ItemsPropertiesUpdated(const zethropol::devicecenter::DBusMenuPropertyList &updatedProps,
                                const QList<int> &removedProps);

private:
    DBusMenuObject *m_menu = nullptr;
};

StatusNotifierItemAdapter::StatusNotifierItemAdapter(QObject *parent)
    : ITrayAdapter(parent)
    , m_serviceName(QStringLiteral("org.kde.StatusNotifierItem-%1-1")
                        .arg(QCoreApplication::applicationPid()))
{
    registerDBusMenuMetaTypes();
}

StatusNotifierItemAdapter::~StatusNotifierItemAdapter()
{
    shutdown();
}

bool StatusNotifierItemAdapter::initialize()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        m_busConnected = false;
        m_registered = false;
        emit registrationChanged(false);
        return false;
    }

    m_busConnected = true;

    if (!m_sniObject) {
        m_sniObject = new StatusNotifierItemDBusObject(this);
        connect(m_sniObject, &StatusNotifierItemDBusObject::activateCalled,
                this, &ITrayAdapter::activateRequested);
    }
    if (!m_menuObject) {
        m_menuObject = new DBusMenuObject(this);
        new DBusMenuAdaptor(m_menuObject);
        connect(m_menuObject, &DBusMenuObject::itemTriggered,
                this, &ITrayAdapter::menuActionTriggered);
        if (!m_menuItems.isEmpty()) {
            m_menuObject->setItems(m_menuItems);
        }
    }

    if (!bus.registerService(m_serviceName)) {
        m_registered = false;
        emit registrationChanged(false);
        return false;
    }

    bus.registerObject(QStringLiteral("/StatusNotifierItem"), m_sniObject,
                       QDBusConnection::ExportAllSlots
                       | QDBusConnection::ExportAllProperties
                       | QDBusConnection::ExportAllSignals);
    bus.registerObject(QStringLiteral("/MenuBar"), m_menuObject,
                       QDBusConnection::ExportAdaptors);

    if (!m_watcher) {
        m_watcher = new QDBusServiceWatcher(
            QStringLiteral("org.kde.StatusNotifierWatcher"),
            bus,
            QDBusServiceWatcher::WatchForRegistration | QDBusServiceWatcher::WatchForUnregistration,
            this);
        connect(m_watcher, &QDBusServiceWatcher::serviceRegistered, this, [this](const QString &) {
            if (registerWithWatcher()) {
                emit watcherReconnected();
            }
        });
        connect(m_watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this](const QString &) {
            if (m_registered) {
                m_registered = false;
                emit registrationChanged(false);
            }
        });
    }

    return registerWithWatcher();
}

bool StatusNotifierItemAdapter::registerWithWatcher()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        m_registered = false;
        emit registrationChanged(false);
        return false;
    }

    QDBusInterface watcherIface(
        QStringLiteral("org.kde.StatusNotifierWatcher"),
        QStringLiteral("/StatusNotifierWatcher"),
        QStringLiteral("org.kde.StatusNotifierWatcher"),
        bus);
    if (!watcherIface.isValid()) {
        m_registered = false;
        emit registrationChanged(false);
        return false;
    }

    const QDBusReply<void> reply = watcherIface.call(
        QStringLiteral("RegisterStatusNotifierItem"), m_serviceName);
    m_registered = reply.isValid();
    emit registrationChanged(m_registered);
    return m_registered;
}

void StatusNotifierItemAdapter::shutdown()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        bus.unregisterObject(QStringLiteral("/StatusNotifierItem"));
        bus.unregisterObject(QStringLiteral("/MenuBar"));
        if (!m_serviceName.isEmpty()) {
            bus.unregisterService(m_serviceName);
        }
    }
    if (m_registered) {
        m_registered = false;
        emit registrationChanged(false);
    }
}

void StatusNotifierItemAdapter::updateState(const TrayStateSnapshot &state)
{
    if (m_state == state) return;
    m_state = state;
    if (m_sniObject) {
        m_sniObject->applyState(state);
    }
}

void StatusNotifierItemAdapter::updateMenu(const QList<TrayMenuItem> &items)
{
    if (m_menuItems == items) return;
    m_menuItems = items;
    if (!m_menuObject) {
        m_menuObject = new DBusMenuObject(this);
        new DBusMenuAdaptor(m_menuObject);
        connect(m_menuObject, &DBusMenuObject::itemTriggered,
                this, &ITrayAdapter::menuActionTriggered);
    }
    m_menuObject->setItems(items);
}

DBusMenuLayoutItem StatusNotifierItemAdapter::buildDBusMenuLayout() const
{
    return m_menuObject ? m_menuObject->buildRootLayout() : DBusMenuLayoutItem{};
}

QString StatusNotifierItemAdapter::dbusMenuIntrospectionXml()
{
    const int idx = DBusMenuAdaptor::staticMetaObject.indexOfClassInfo("D-Bus Introspection");
    if (idx < 0) return {};
    return QString::fromUtf8(DBusMenuAdaptor::staticMetaObject.classInfo(idx).value());
}

} // namespace zethropol::devicecenter

#include "StatusNotifierItemAdapter.moc"
