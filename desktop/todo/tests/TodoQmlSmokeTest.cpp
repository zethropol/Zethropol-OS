#include "TaskModel.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::todo;

namespace {

QQuickItem *findVisualItemByObjectName(QQuickItem *root, const QString &name)
{
    if (!root) {
        return nullptr;
    }
    if (root->objectName() == name) {
        return root;
    }
    const QList<QQuickItem *> children = root->childItems();
    for (QQuickItem *child : children) {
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

class TodoQmlSmokeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void mainQmlEndToEndSmokeTest()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath(QStringLiteral("tasks.json"));

        TaskModel model(jsonPath);
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.rootContext()->setContextProperty(QStringLiteral("TaskBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Todo/qml/Main.qml")));

        QVERIFY2(!engine.rootObjects().isEmpty(), "Main.qml failed to instantiate");
        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        // Empty state is visible initially
        QQuickItem *emptyBox = findVisualItemByObjectName(win->contentItem(), QStringLiteral("emptyStateBox"));
        QVERIFY(emptyBox != nullptr);
        QCOMPARE(emptyBox->isVisible(), true);

        // Quick-add a task via QML input + button
        QQuickItem *quickInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("quickAddInput"));
        QQuickItem *quickBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("quickAddButton"));
        QVERIFY(quickInput != nullptr);
        QVERIFY(quickBtn != nullptr);

        quickInput->setProperty("text", QStringLiteral("İlk Zethropol görevi"));
        QCoreApplication::processEvents();
        clickItem(win, quickBtn);

        QCOMPARE(model.totalCount(), 1);
        QCOMPARE(model.activeCount(), 1);
        QCOMPARE(emptyBox->isVisible(), false);

        // Add a high-priority task via editor dialog
        QQuickItem *newTaskBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("newTaskButton"));
        clickItem(win, newTaskBtn);

        QObject *editorDialog = win->findChild<QObject *>(QStringLiteral("taskEditorDialog"));
        QVERIFY(editorDialog != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(editorDialog->property("opened").toBool(), true, 2000);

        QQuickItem *editorTitle = findVisualItemByObjectName(win->contentItem(), QStringLiteral("editorTitleInput"));
        QQuickItem *editorNotes = findVisualItemByObjectName(win->contentItem(), QStringLiteral("editorNotesInput"));
        QQuickItem *editorHigh = findVisualItemByObjectName(win->contentItem(), QStringLiteral("editorPriorityHigh"));
        QQuickItem *editorTag = findVisualItemByObjectName(win->contentItem(), QStringLiteral("editorTagInput"));
        QQuickItem *editorSave = findVisualItemByObjectName(win->contentItem(), QStringLiteral("editorSaveButton"));
        QVERIFY(editorTitle && editorNotes && editorHigh && editorTag && editorSave);

        editorTitle->setProperty("text", QStringLiteral("Kritik güvenlik kontrolü"));
        editorNotes->setProperty("text", QStringLiteral("PolicyKit kurallarını gözden geçir"));
        editorTag->setProperty("text", QStringLiteral("Güvenlik"));
        clickItem(win, editorHigh);
        clickItem(win, editorSave);

        QTRY_COMPARE_WITH_TIMEOUT(editorDialog->property("opened").toBool(), false, 2000);
        QCOMPARE(model.totalCount(), 2);
        QCOMPARE(model.highPriorityCount(), 1);

        // Toggle completion on row 0 (high priority task is sorted first)
        QQuickItem *checkbox0 = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(
            (checkbox0 = findVisualItemByObjectName(win->contentItem(), QStringLiteral("taskCheckboxMouse_0"))) != nullptr,
            2000);
        clickItem(win, checkbox0);
        QCOMPARE(model.completedCount(), 1);
        QCOMPARE(model.activeCount(), 1);

        // Filter completed
        QQuickItem *filterCompleted = findVisualItemByObjectName(win->contentItem(), QStringLiteral("filterCompletedButton"));
        clickItem(win, filterCompleted);
        QCOMPARE(model.filterMode(), QStringLiteral("completed"));
        QCOMPARE(model.filteredCount(), 1);

        // Clear completed opens confirm dialog; confirming deletes completed tasks
        QQuickItem *clearBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("clearCompletedButton"));
        clickItem(win, clearBtn);

        QObject *confirmDialog = win->findChild<QObject *>(QStringLiteral("confirmActionDialog"));
        QVERIFY(confirmDialog != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), true, 2000);
        QCOMPARE(model.completedCount(), 1); // not deleted before confirmation

        QQuickItem *confirmAccept = findVisualItemByObjectName(win->contentItem(), QStringLiteral("confirmAcceptButton"));
        clickItem(win, confirmAccept);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), false, 2000);
        QCOMPARE(model.completedCount(), 0);
        QCOMPARE(model.totalCount(), 1);

        // Switch back to All and verify delete confirmation dialog
        QQuickItem *filterAll = findVisualItemByObjectName(win->contentItem(), QStringLiteral("filterAllButton"));
        clickItem(win, filterAll);
        QCOMPARE(model.filteredCount(), 1);

        QQuickItem *deleteBtn0 = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(
            (deleteBtn0 = findVisualItemByObjectName(win->contentItem(), QStringLiteral("taskDeleteButton_0"))) != nullptr,
            2000);
        clickItem(win, deleteBtn0);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), true, 2000);

        QQuickItem *confirmCancel = findVisualItemByObjectName(win->contentItem(), QStringLiteral("confirmCancelButton"));
        clickItem(win, confirmCancel);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), false, 2000);
        QCOMPARE(model.totalCount(), 1);

        // Confirm delete
        clickItem(win, deleteBtn0);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), true, 2000);
        clickItem(win, confirmAccept);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), false, 2000);
        QCOMPARE(model.totalCount(), 0);
        QCOMPARE(emptyBox->isVisible(), true);
    }
};

QTEST_MAIN(TodoQmlSmokeTest)
#include "TodoQmlSmokeTest.moc"
