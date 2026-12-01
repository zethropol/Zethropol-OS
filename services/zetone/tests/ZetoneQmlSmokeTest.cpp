#include "ZetoneModel.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::zetone;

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

class ZetoneQmlSmokeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void studioQmlLoadsAndComposesTurkishTrack()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ZetoneModel model(tempDir.path());
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.rootContext()->setContextProperty(QStringLiteral("ZetoneBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zetone/qml/Main.qml")));

        QVERIFY2(!engine.rootObjects().isEmpty(), "Main.qml failed to instantiate");
        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *topicInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zetoneTopicInput"));
        QQuickItem *composeBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zetoneComposeButton"));
        QVERIFY(topicInput && composeBtn);

        topicInput->setProperty("text", QStringLiteral("Mavi ufukta yeni başlangıç"));
        QCoreApplication::processEvents();
        clickItem(win, composeBtn);

        QCOMPARE(model.totalCount(), 1);
        QVERIFY(!model.lastLyrics().isEmpty());
        QVERIFY(!model.lastAudioPath().isEmpty());
    }
};

QTEST_MAIN(ZetoneQmlSmokeTest)
#include "ZetoneQmlSmokeTest.moc"
