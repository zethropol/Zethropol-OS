#include "QuickAccessModel.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QUrl>
#include <QtQml>
#include <QtTest>

namespace {

class MockPlasmaTypes : public QObject {
    Q_OBJECT
public:
    enum BackgroundHints {
        NoBackground = 0,
        DefaultBackground = 1,
    };
    Q_ENUM(BackgroundHints)

    enum FormFactor {
        Planar = 0,
        MediaCenter = 1,
        Horizontal = 2,
        Vertical = 3,
        Application = 4,
    };
    Q_ENUM(FormFactor)
};

class MockQuickAccessConfig : public QObject {
    Q_OBJECT
    Q_PROPERTY(int desktopOpacity READ desktopOpacity WRITE setDesktopOpacity NOTIFY desktopOpacityChanged)
    Q_PROPERTY(int popupOpacity READ popupOpacity WRITE setPopupOpacity NOTIFY popupOpacityChanged)
    Q_PROPERTY(bool useCustomGlassBackground READ useCustomGlassBackground WRITE setUseCustomGlassBackground NOTIFY useCustomGlassBackgroundChanged)
    Q_PROPERTY(bool hideMissingPaths READ hideMissingPaths WRITE setHideMissingPaths NOTIFY hideMissingPathsChanged)

public:
    explicit MockQuickAccessConfig(QObject *parent = nullptr) : QObject(parent) {}

    int desktopOpacity() const { return m_desktopOpacity; }
    void setDesktopOpacity(int v) { if (m_desktopOpacity != v) { m_desktopOpacity = v; emit desktopOpacityChanged(); } }
    int popupOpacity() const { return m_popupOpacity; }
    void setPopupOpacity(int v) { if (m_popupOpacity != v) { m_popupOpacity = v; emit popupOpacityChanged(); } }
    bool useCustomGlassBackground() const { return m_useCustomGlassBackground; }
    void setUseCustomGlassBackground(bool v) { if (m_useCustomGlassBackground != v) { m_useCustomGlassBackground = v; emit useCustomGlassBackgroundChanged(); } }
    bool hideMissingPaths() const { return m_hideMissingPaths; }
    void setHideMissingPaths(bool v) { if (m_hideMissingPaths != v) { m_hideMissingPaths = v; emit hideMissingPathsChanged(); } }

signals:
    void desktopOpacityChanged();
    void popupOpacityChanged();
    void useCustomGlassBackgroundChanged();
    void hideMissingPathsChanged();

private:
    int m_desktopOpacity = 90;
    int m_popupOpacity = 95;
    bool m_useCustomGlassBackground = true;
    bool m_hideMissingPaths = false;
};

class MockPlasmoidAttached : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(int backgroundHints READ backgroundHints WRITE setBackgroundHints NOTIFY backgroundHintsChanged)
    Q_PROPERTY(int formFactor READ formFactor WRITE setFormFactor NOTIFY formFactorChanged)
    Q_PROPERTY(QObject *configuration READ configuration CONSTANT)

public:
    explicit MockPlasmoidAttached(QObject *parent = nullptr)
        : QObject(parent)
        , m_config(new MockQuickAccessConfig(this))
    {}

    QString title() const { return m_title; }
    void setTitle(const QString &t) { if (m_title != t) { m_title = t; emit titleChanged(); } }
    int backgroundHints() const { return m_backgroundHints; }
    void setBackgroundHints(int h) { if (m_backgroundHints != h) { m_backgroundHints = h; emit backgroundHintsChanged(); } }
    int formFactor() const { return m_formFactor; }
    void setFormFactor(int f) { if (m_formFactor != f) { m_formFactor = f; emit formFactorChanged(); } }
    QObject *configuration() const { return m_config; }

signals:
    void titleChanged();
    void backgroundHintsChanged();
    void formFactorChanged();

private:
    QString m_title;
    int m_backgroundHints = MockPlasmaTypes::NoBackground;
    int m_formFactor = MockPlasmaTypes::Planar;
    MockQuickAccessConfig *m_config = nullptr;
};

class MockPlasmoid : public QObject {
    Q_OBJECT
public:
    static MockPlasmoidAttached *qmlAttachedProperties(QObject *object)
    {
        return new MockPlasmoidAttached(object);
    }
};

class MockPlasmoidItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QQmlComponent *compactRepresentation READ compactRepresentation WRITE setCompactRepresentation NOTIFY compactRepresentationChanged)
    Q_PROPERTY(QQmlComponent *fullRepresentation READ fullRepresentation WRITE setFullRepresentation NOTIFY fullRepresentationChanged)
    Q_PROPERTY(QQmlComponent *preferredRepresentation READ preferredRepresentation WRITE setPreferredRepresentation NOTIFY preferredRepresentationChanged)
    Q_PROPERTY(bool expanded READ expanded WRITE setExpanded NOTIFY expandedChanged)

public:
    explicit MockPlasmoidItem(QQuickItem *parent = nullptr) : QQuickItem(parent) {}

    QQmlComponent *compactRepresentation() const { return m_compact; }
    void setCompactRepresentation(QQmlComponent *c) { if (m_compact != c) { m_compact = c; emit compactRepresentationChanged(); } }
    QQmlComponent *fullRepresentation() const { return m_full; }
    void setFullRepresentation(QQmlComponent *c) { if (m_full != c) { m_full = c; emit fullRepresentationChanged(); } }
    QQmlComponent *preferredRepresentation() const { return m_preferred; }
    void setPreferredRepresentation(QQmlComponent *c) { if (m_preferred != c) { m_preferred = c; emit preferredRepresentationChanged(); } }
    bool expanded() const { return m_expanded; }
    void setExpanded(bool e) { if (m_expanded != e) { m_expanded = e; emit expandedChanged(); } }

signals:
    void compactRepresentationChanged();
    void fullRepresentationChanged();
    void preferredRepresentationChanged();
    void expandedChanged();

private:
    QQmlComponent *m_compact = nullptr;
    QQmlComponent *m_full = nullptr;
    QQmlComponent *m_preferred = nullptr;
    bool m_expanded = false;
};

QQuickItem *findVisualItemByObjectName(QQuickItem *root, const QString &name)
{
    if (!root) {
        return nullptr;
    }
    if (root->objectName() == name) {
        return root;
    }
    for (QQuickItem *child : root->childItems()) {
        if (QQuickItem *found = findVisualItemByObjectName(child, name)) {
            return found;
        }
    }
    return nullptr;
}

void clickItem(QQuickWindow *win, QQuickItem *item)
{
    QVERIFY(win != nullptr);
    QVERIFY(item != nullptr);
    const QPointF pt = item->mapToScene(QPointF(item->width() * 0.5, item->height() * 0.5));
    QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, pt.toPoint());
    QCoreApplication::processEvents();
}

} // namespace

QML_DECLARE_TYPEINFO(MockPlasmoid, QML_HAS_ATTACHED_PROPERTIES)

class QuickAccessQmlTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
        qmlRegisterUncreatableType<MockPlasmaTypes>("org.kde.plasma.core", 1, 0, "Types", QStringLiteral("enum"));
        qmlRegisterType<MockPlasmoidItem>("org.kde.plasma.plasmoid", 1, 0, "PlasmoidItem");
        qmlRegisterUncreatableType<MockPlasmoid>("org.kde.plasma.plasmoid", 1, 0, "Plasmoid", QStringLiteral("attached"));
    }

    void metadataIsValidPlasma6Widget()
    {
        QFile f(QStringLiteral(QUICKACCESS_METADATA_JSON));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        QVERIFY(doc.isObject());
        const QJsonObject root = doc.object();
        QCOMPARE(root.value(QStringLiteral("KPackageStructure")).toString(), QStringLiteral("Plasma/Applet"));
        QCOMPARE(root.value(QStringLiteral("X-Plasma-API-Minimum-Version")).toString(), QStringLiteral("6.0"));
        const QJsonObject kplugin = root.value(QStringLiteral("KPlugin")).toObject();
        QCOMPARE(kplugin.value(QStringLiteral("Id")).toString(), QStringLiteral("org.zethropol.plasma.quickaccess"));
        QCOMPARE(kplugin.value(QStringLiteral("Name")).toString(), QStringLiteral("Zethropol Hızlı Erişim"));
        QCOMPARE(kplugin.value(QStringLiteral("Icon")).toString(), QStringLiteral("zethropol-quick-access-widget"));
    }

    void widgetQmlEndToEndFlow()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString fakeHome = tempDir.filePath(QStringLiteral("home"));
        QVERIFY(QDir().mkpath(fakeHome + QStringLiteral("/Zethropol-OS")));
        const QString jsonPath = tempDir.filePath(QStringLiteral("items.json"));

        QQmlEngine engine;
        engine.addImportPath(QStringLiteral(QUICKACCESS_QML_IMPORT_DIR));
        engine.addImportPath(QStringLiteral(QUICKACCESS_TEST_STUB_IMPORT_DIR));

        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        const QUrl mainUrl = QUrl::fromLocalFile(QStringLiteral(QUICKACCESS_UI_DIR) + QStringLiteral("/main.qml"));
        QQmlComponent rootComp(&engine, mainUrl);
        QVERIFY2(rootComp.isReady(), qPrintable(rootComp.errorString()));

        QScopedPointer<QObject> rootObj(rootComp.create());
        QVERIFY(rootObj != nullptr);
        auto *plasmoidItem = qobject_cast<MockPlasmoidItem *>(rootObj.data());
        QVERIFY(plasmoidItem != nullptr);

        QObject *modelObj = rootObj->property("accessModelRef").value<QObject *>();
        QVERIFY(modelObj != nullptr);
        modelObj->setProperty("homeOverride", fakeHome);
        modelObj->setProperty("storagePath", jsonPath);
        modelObj->setProperty("dryRunOpen", true);
        QCOMPARE(modelObj->property("totalCount").toInt(), 8);

        QQmlComponent *fullComp = plasmoidItem->fullRepresentation();
        QVERIFY(fullComp != nullptr);
        QScopedPointer<QObject> fullObj(fullComp->create(qmlContext(rootObj.data())));
        QVERIFY2(fullObj != nullptr, qPrintable(fullComp->errorString()));
        auto *fullItem = qobject_cast<QQuickItem *>(fullObj.data());
        QVERIFY(fullItem != nullptr);

        QQuickWindow win;
        win.resize(680, 500);
        fullItem->setParentItem(win.contentItem());
        fullItem->setWidth(680);
        fullItem->setHeight(500);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win, 5000));
        QCoreApplication::processEvents();

        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        // 1. Add custom link via dialog
        QQuickItem *addBtn = findVisualItemByObjectName(fullItem, QStringLiteral("addAccessItemButton"));
        clickItem(&win, addBtn);

        QObject *addDialog = fullItem->findChild<QObject *>(QStringLiteral("addAccessItemDialog"));
        QVERIFY(addDialog != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(addDialog->property("opened").toBool(), true, 2000);

        QQuickItem *nameInput = findVisualItemByObjectName(win.contentItem(), QStringLiteral("addAccessNameInput"));
        QQuickItem *targetInput = findVisualItemByObjectName(win.contentItem(), QStringLiteral("addAccessTargetInput"));
        QQuickItem *saveBtn = findVisualItemByObjectName(win.contentItem(), QStringLiteral("addAccessSaveButton"));
        QVERIFY(nameInput && targetInput && saveBtn);

        nameInput->setProperty("text", QStringLiteral("Zethropol Docs"));
        targetInput->setProperty("text", QStringLiteral("https://docs.zethropol.org"));
        QCoreApplication::processEvents();
        clickItem(&win, saveBtn);
        QTRY_COMPARE_WITH_TIMEOUT(addDialog->property("opened").toBool(), false, 2000);
        QCOMPARE(modelObj->property("totalCount").toInt(), 9);

        // 2. Filter links and open item
        QQuickItem *linkFilterBtn = findVisualItemByObjectName(fullItem, QStringLiteral("filterLinkAccessButton"));
        clickItem(&win, linkFilterBtn);
        QCOMPARE(modelObj->property("filterMode").toString(), QStringLiteral("link"));
        QCOMPARE(modelObj->property("filteredCount").toInt(), 1);

        QQuickItem *openBtn0 = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(
            (openBtn0 = findVisualItemByObjectName(fullItem, QStringLiteral("openAccessButton_0"))) != nullptr,
            2000);
        clickItem(&win, openBtn0);
        QCOMPARE(modelObj->property("lastOpenedName").toString(), QStringLiteral("Zethropol Docs"));
        QCOMPARE(modelObj->property("lastOpenedUrl").toString(), QStringLiteral("https://docs.zethropol.org"));

        // 3. Remove item with confirmation dialog (cancel then confirm)
        QQuickItem *removeBtn0 = findVisualItemByObjectName(fullItem, QStringLiteral("removeAccessButton_0"));
        QVERIFY(removeBtn0 != nullptr);
        clickItem(&win, removeBtn0);

        QObject *confirmDialog = fullItem->findChild<QObject *>(QStringLiteral("confirmRemoveAccessDialog"));
        QVERIFY(confirmDialog != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), true, 2000);
        QCOMPARE(modelObj->property("totalCount").toInt(), 9);

        QQuickItem *cancelBtn = findVisualItemByObjectName(win.contentItem(), QStringLiteral("confirmRemoveAccessCancelButton"));
        clickItem(&win, cancelBtn);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), false, 2000);
        QCOMPARE(modelObj->property("totalCount").toInt(), 9);

        clickItem(&win, removeBtn0);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), true, 2000);
        QQuickItem *acceptBtn = findVisualItemByObjectName(win.contentItem(), QStringLiteral("confirmRemoveAccessAcceptButton"));
        clickItem(&win, acceptBtn);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), false, 2000);
        QCOMPARE(modelObj->property("totalCount").toInt(), 8);
    }
};

QTEST_MAIN(QuickAccessQmlTest)
#include "QuickAccessQmlTest.moc"
