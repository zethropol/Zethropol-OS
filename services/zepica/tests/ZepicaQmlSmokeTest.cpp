#include "ZepicaModel.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::zepica;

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

class ZepicaQmlSmokeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void studioQmlLoadsAndGeneratesBothModes()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ZepicaModel model(tempDir.path());
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/Main.qml")));

        QVERIFY2(!engine.rootObjects().isEmpty(), "Main.qml failed to instantiate");
        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *promptInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaPromptInput"));
        QQuickItem *genBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaGenerateButton"));
        QQuickItem *photoBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("modePhotoButton"));
        QVERIFY(promptInput && genBtn && photoBtn);

        // 1. Generate Anime image
        promptInput->setProperty("text", QStringLiteral("Zethropol neon anime sahnesi"));
        QCoreApplication::processEvents();
        clickItem(win, genBtn);
        QCOMPARE(model.totalCount(), 1);
        QVERIFY(!model.lastGeneratedImagePath().isEmpty());

        // 2. Switch to Photorealistic mode and generate
        clickItem(win, photoBtn);
        QCOMPARE(model.activeMode(), QStringLiteral("photorealistic"));
        promptInput->setProperty("text", QStringLiteral("Fotogerçekçi stüdyo portresi"));
        QCoreApplication::processEvents();
        clickItem(win, genBtn);
        QCOMPARE(model.totalCount(), 2);
    }
};

QTEST_MAIN(ZepicaQmlSmokeTest)
#include "ZepicaQmlSmokeTest.moc"
