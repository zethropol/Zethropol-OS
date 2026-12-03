#include "AnchaModel.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::ancha;

namespace {

QQuickItem *findVisualItemByObjectName(QQuickItem *root, const QString &name)
{
    if (!root) return nullptr;
    if (root->objectName() == name) return root;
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

class AnchaQmlSmokeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void consoleQmlLoadsAndRunsPipeline()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        AnchaModel model(tempDir.path());
        model.setAllowMockExecution(true);
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.rootContext()->setContextProperty(QStringLiteral("AnchaBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Ancha/qml/Main.qml")));

        QVERIFY2(!engine.rootObjects().isEmpty(), "Main.qml failed to instantiate");
        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *themeInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("anchaPipelineInput"));
        QQuickItem *startBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("anchaStartPipelineButton"));
        QQuickItem *runBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("anchaRunQueueButton"));
        QVERIFY(themeInput && startBtn && runBtn);

        themeInput->setProperty("text", QStringLiteral("Zethropol Neon Lacivert Albüm"));
        QCoreApplication::processEvents();
        clickItem(win, startBtn);
        QCOMPARE(model.totalJobs(), 3);
        QCOMPARE(model.queuedJobs(), 3);

        clickItem(win, runBtn);
        QCOMPARE(model.completedJobs() + model.degradedJobs() + model.mockedJobs(), 3);
        QCOMPARE(model.queuedJobs(), 0);
    }
};

QTEST_MAIN(AnchaQmlSmokeTest)
#include "AnchaQmlSmokeTest.moc"
