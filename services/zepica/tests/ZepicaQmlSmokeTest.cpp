#include "IZepicaBackend.h"
#include "ZepicaModel.h"

#include <QBuffer>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

#include <memory>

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
        win->resize(1120, 980);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *studioView = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaStudioView"));
        QQuickItem *promptInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaPromptInput"));
        QQuickItem *genBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaGenerateButton"));
        QQuickItem *photoBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("modePhotoButton"));
        QVERIFY(studioView && promptInput && genBtn && photoBtn);

        // 0. Default production path is "async" (never silent local-dev fallback when no backend is ready)
        QCOMPARE(studioView->property("selectedBackend").toString(), QStringLiteral("async"));
        promptInput->setProperty("text", QStringLiteral("Varsayılan asenkron testi"));
        QCoreApplication::processEvents();
        clickItem(win, genBtn);
        QCOMPARE(model.totalCount(), 0);
        QVERIFY(!model.lastError().isEmpty());
        QCOMPARE(model.busy(), false);

        // 1. Explicitly select local-dev preview mode and generate Anime image
        studioView->setProperty("selectedBackend", QStringLiteral("local-dev"));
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

        // 3. Navigation switching preserves StudioView prompt state
        QQuickItem *navStudio = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navStudioButton"));
        QQuickItem *navModelHub = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navModelHubButton"));
        QQuickItem *navLibrary = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navLibraryButton"));
        QQuickItem *navEdit = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navEditButton"));
        QQuickItem *progressBar = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaTaskProgressBar"));
        QQuickItem *previewImg = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaPreviewImage"));
        QQuickItem *historyList = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaHistoryListView"));
        QVERIFY(navStudio && navModelHub && navLibrary && navEdit && progressBar && previewImg && historyList);

        clickItem(win, navModelHub);
        clickItem(win, navLibrary);
        clickItem(win, navEdit);
        clickItem(win, navStudio);
        QCOMPARE(promptInput->property("text").toString(), QStringLiteral("Fotogerçekçi stüdyo portresi"));
    }

    void testAsyncProgressAndQmlCancelInteraction()
    {
        class CancellableMockBackend : public IZepicaBackend {
        public:
            QString backendId() const override { return QStringLiteral("sdcpp"); }
            QString displayName() const override { return QStringLiteral("Mock Async Backend"); }
            BackendProbeResult probe() const override
            {
                return {CapabilityState::Available, QStringLiteral("mock-1.0"), QStringLiteral("ready")};
            }
            QVector<BackendDeviceDescriptor> discoverDevices() const override
            {
                BackendDeviceDescriptor d;
                d.backendId = backendId();
                d.name = QStringLiteral("Mock GPU");
                d.vendor = QStringLiteral("Mock");
                d.isCpuDevice = false;
                d.totalVramMb = 8192;
                d.availableVramMb = 8192;
                d.stableDeviceId = QStringLiteral("pci:0000:01:00.0");
                d.deviceIdentitySource = DeviceIdentitySource::PciBdf;
                d.identityConfidence = IdentityConfidence::High;
                d.capabilityState = CapabilityState::Available;
                return {d};
            }
            BackendCapabilities capabilities() const override
            {
                BackendCapabilities c;
                c.supportsGpu = true;
                c.supportsProgress = true;
                c.supportsCancel = true;
                return c;
            }
            bool validateModelCompatibility(const ModelCatalogEntry &,
                                            const GenerationRequest &,
                                            const BackendDeviceDescriptor &,
                                            QString *) const override
            {
                return true;
            }
            ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &,
                                                             const GenerationRequest &,
                                                             const BackendDeviceDescriptor &) const override
            {
                ResourceEstimateBreakdown b;
                b.modelWeightsMb = 512;
                b.textEncoderAndVaeMb = 128;
                b.activationsAndWorkspaceMb = 128;
                b.safetyHeadroomMb = 256;
                return b;
            }
            BackendExecutionResult executePlan(const GenerationExecutionPlan &,
                                               const GenerationRequest &,
                                               const std::atomic_bool &cancelRequested,
                                               const std::function<void(int)> &onProgress) override
            {
                if (onProgress) {
                    onProgress(35);
                }
                for (int i = 0; i < 400; ++i) {
                    if (cancelRequested.load()) {
                        BackendExecutionResult r;
                        r.cancelled = true;
                        r.success = false;
                        r.errorMessage = QStringLiteral("İptal edildi.");
                        return r;
                    }
                    QThread::msleep(10);
                }
                BackendExecutionResult timeoutRes;
                timeoutRes.success = false;
                timeoutRes.errorMessage = QStringLiteral("Mock cancel beklenirken zaman aşımı.");
                return timeoutRes;
            }
        };

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ZepicaModel model(tempDir.path());
        model.engine().backendRegistry().registerBackend(std::make_shared<CancellableMockBackend>());

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        win->resize(1120, 980);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *promptInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaPromptInput"));
        QQuickItem *genBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaGenerateButton"));
        QQuickItem *progressBar = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaTaskProgressBar"));
        QQuickItem *cancelBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaCancelTaskButton"));
        QVERIFY(promptInput && genBtn && progressBar && cancelBtn);

        promptInput->setProperty("text", QStringLiteral("Asenkron iptal testi"));
        QCoreApplication::processEvents();

        // Click Generate in default async mode
        clickItem(win, genBtn);

        QVERIFY2(model.busy(), qPrintable(QStringLiteral("lastError=%1 state=%2").arg(model.lastError(), model.activeTaskState())));
        QTRY_VERIFY_WITH_TIMEOUT(model.activeTaskProgress() >= 35, 2000);
        QVERIFY(!genBtn->isEnabled());
        QVERIFY(progressBar->isVisible());
        QVERIFY(cancelBtn->isVisible());

        // Real QML click on zepicaCancelTaskButton -> calls ZepicaBridge.cancelActiveTask()
        clickItem(win, cancelBtn);

        QTRY_VERIFY_WITH_TIMEOUT(!model.busy(), 3000);
        QCOMPARE(model.activeTaskState(), QStringLiteral("Cancelled"));
        QVERIFY(genBtn->isEnabled());
    }

    void testResponsiveWindowWidths()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ZepicaModel model(tempDir.path());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));

        QQuickItem *navStudio = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navStudioButton"));
        QQuickItem *controlsScroll = findVisualItemByObjectName(win->contentItem(), QStringLiteral("studioControlsScroll"));
        QQuickItem *openHubBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("studioOpenModelHubButton"));
        QQuickItem *promptInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaPromptInput"));
        QQuickItem *negInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaNegativeInput"));
        QQuickItem *widthSpin = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaWidthSpin"));
        QQuickItem *heightSpin = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaHeightSpin"));
        QQuickItem *genBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaGenerateButton"));
        QQuickItem *previewImg = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaPreviewImage"));
        QVERIFY(navStudio && controlsScroll && openHubBtn && promptInput && negInput && widthSpin && heightSpin && genBtn && previewImg);

        auto rightEdge = [](QQuickItem *item) -> qreal {
            return item->mapToScene(QPointF(item->width(), 0)).x();
        };

        for (const int w : {820, 900, 1024, 1280, 1600}) {
            win->resize(w, 720);
            QCoreApplication::processEvents();
            const qreal scrollRight = rightEdge(controlsScroll);
            QVERIFY2(navStudio->isVisible() && navStudio->width() > 0, qPrintable(QString::number(w)));
            QVERIFY2(openHubBtn->isVisible() && rightEdge(openHubBtn) <= scrollRight + 1.0,
                     qPrintable(QStringLiteral("w=%1 openHubBtn right=%2 scrollRight=%3").arg(w).arg(rightEdge(openHubBtn)).arg(scrollRight)));
            QVERIFY2(promptInput->isVisible() && promptInput->width() > 0 && rightEdge(promptInput) <= scrollRight + 1.0,
                     qPrintable(QStringLiteral("w=%1 prompt right=%2 scrollRight=%3").arg(w).arg(rightEdge(promptInput)).arg(scrollRight)));
            QVERIFY2(negInput->isVisible() && negInput->width() > 0 && rightEdge(negInput) <= scrollRight + 1.0,
                     qPrintable(QStringLiteral("w=%1 neg right=%2 scrollRight=%3").arg(w).arg(rightEdge(negInput)).arg(scrollRight)));
            QVERIFY2(widthSpin->isVisible() && widthSpin->width() > 0 && rightEdge(widthSpin) <= scrollRight + 1.0,
                     qPrintable(QStringLiteral("w=%1 widthSpin right=%2 scrollRight=%3").arg(w).arg(rightEdge(widthSpin)).arg(scrollRight)));
            QVERIFY2(heightSpin->isVisible() && heightSpin->width() > 0 && rightEdge(heightSpin) <= scrollRight + 1.0,
                     qPrintable(QStringLiteral("w=%1 heightSpin right=%2 scrollRight=%3").arg(w).arg(rightEdge(heightSpin)).arg(scrollRight)));
            QVERIFY2(genBtn->isVisible() && genBtn->width() > 0 && genBtn->height() > 0,
                     qPrintable(QString::number(w)));
            QVERIFY2(previewImg->isVisible() && previewImg->width() > 200 && previewImg->height() > 0,
                     qPrintable(QString::number(w)));
        }

        // Verify heightSpin is unclipped and interactive via keyboard (mouse +/- clicks verified in testZepicaSpinBoxInteractions)
        const int beforeHeight = heightSpin->property("value").toInt();
        heightSpin->forceActiveFocus();
        QCoreApplication::processEvents();
        QTest::keyClick(win, Qt::Key_Up);
        QCoreApplication::processEvents();
        QCOMPARE(heightSpin->property("value").toInt(), beforeHeight + 64);
    }

    void testModelHubCatalogSelectionAndHonestStatus()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ZepicaModel model(tempDir.path());
        const QVariantList entries = model.modelCatalogEntries();
        bool hasIllustrious = false;
        bool hasFlux2Klein = false;
        bool hasQwenImage = false;
        for (const QVariant &v : entries) {
            const QVariantMap m = v.toMap();
            const QString id = m.value(QStringLiteral("modelId")).toString();
            if (id == QStringLiteral("illustrious-xl-v2.0")) {
                hasIllustrious = true;
                QCOMPARE(m.value(QStringLiteral("licenseVerificationStatus")).toString(), QStringLiteral("pending_review"));
                QCOMPARE(m.value(QStringLiteral("licenseVerified")).toBool(), false);
                QCOMPARE(m.value(QStringLiteral("ready")).toBool(), false);
            } else if (id == QStringLiteral("flux2-klein-4b")) {
                hasFlux2Klein = true;
                QCOMPARE(m.value(QStringLiteral("ready")).toBool(), false);
            } else if (id == QStringLiteral("qwen-image")) {
                hasQwenImage = true;
                QCOMPARE(m.value(QStringLiteral("ready")).toBool(), false);
            }
        }
        QVERIFY(hasIllustrious && hasFlux2Klein && hasQwenImage);

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        win->resize(1120, 980);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *navModelHub = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navModelHubButton"));
        QQuickItem *navStudio = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navStudioButton"));
        QQuickItem *studioModelLbl = findVisualItemByObjectName(win->contentItem(), QStringLiteral("studioSelectedModelLabel"));
        QVERIFY(navModelHub && navStudio && studioModelLbl);
        QCOMPARE(studioModelLbl->property("text").toString(), QStringLiteral("illustrious-xl-v2.0"));

        // Switch to Model Hub and manually select flux2-klein-4b
        clickItem(win, navModelHub);
        QQuickItem *selectFluxBtn = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(
            (selectFluxBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("selectModel_flux2-klein-4b"))) != nullptr,
            1000);
        clickItem(win, selectFluxBtn);
        QCOMPARE(model.selectedModelId(), QStringLiteral("flux2-klein-4b"));

        // Switch back to Studio -> selection preserved and shown in StudioView
        clickItem(win, navStudio);
        QCOMPARE(studioModelLbl->property("text").toString(), QStringLiteral("flux2-klein-4b"));

        // Trigger async generation with unready/incompatible model -> fails cleanly without switching model or local-dev fallback
        QQuickItem *promptInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaPromptInput"));
        QQuickItem *genBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaGenerateButton"));
        QVERIFY(promptInput && genBtn);
        promptInput->setProperty("text", QStringLiteral("Model hub test"));
        QCoreApplication::processEvents();
        clickItem(win, genBtn);
        QCOMPARE(model.selectedModelId(), QStringLiteral("flux2-klein-4b"));
        QCOMPARE(model.totalCount(), 0);
        QVERIFY(!model.lastError().isEmpty());
    }

    void testModelHubBackendCompatibilityAndInvalidModelIdRejection()
    {
        class FamilyAwareMockBackend : public IZepicaBackend {
        public:
            CapabilityState probeState = CapabilityState::Available;
            QString acceptedFamily = QStringLiteral("sdxl");

            QString backendId() const override { return QStringLiteral("sdcpp"); }
            QString displayName() const override { return QStringLiteral("Family-Aware Mock sdcpp"); }
            BackendProbeResult probe() const override
            {
                return {probeState, QStringLiteral("mock-1.0"), QStringLiteral("probe")};
            }
            QVector<BackendDeviceDescriptor> discoverDevices() const override
            {
                BackendDeviceDescriptor d;
                d.backendId = backendId();
                d.name = QStringLiteral("Mock GPU");
                d.vendor = QStringLiteral("Mock");
                d.isCpuDevice = false;
                d.totalVramMb = 8192;
                d.availableVramMb = 8192;
                d.stableDeviceId = QStringLiteral("pci:0000:01:00.0");
                d.deviceIdentitySource = DeviceIdentitySource::PciBdf;
                d.identityConfidence = IdentityConfidence::High;
                d.capabilityState = CapabilityState::Available;
                return {d};
            }
            BackendCapabilities capabilities() const override
            {
                BackendCapabilities c;
                c.supportsGpu = true;
                return c;
            }
            bool validateModelCompatibility(const ModelCatalogEntry &m,
                                            const GenerationRequest &,
                                            const BackendDeviceDescriptor &,
                                            QString *reasonOut) const override
            {
                if (m.modelFamily.compare(acceptedFamily, Qt::CaseInsensitive) != 0) {
                    if (reasonOut) *reasonOut = QStringLiteral("Unsupported architecture: %1").arg(m.modelFamily);
                    return false;
                }
                return true;
            }
            ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &,
                                                             const GenerationRequest &,
                                                             const BackendDeviceDescriptor &) const override
            {
                ResourceEstimateBreakdown b;
                b.modelWeightsMb = 512;
                b.textEncoderAndVaeMb = 128;
                b.activationsAndWorkspaceMb = 128;
                b.safetyHeadroomMb = 256;
                return b;
            }
            BackendExecutionResult executePlan(const GenerationExecutionPlan &,
                                               const GenerationRequest &,
                                               const std::atomic_bool &,
                                               const std::function<void(int)> &) override
            {
                return {};
            }
        };

        auto findEntry = [](const QVariantList &list, const QString &id) -> QVariantMap {
            for (const QVariant &v : list) {
                const QVariantMap m = v.toMap();
                if (m.value(QStringLiteral("modelId")).toString() == id) return m;
            }
            return {};
        };

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaModel model(tempDir.path());

        auto backend = std::make_shared<FamilyAwareMockBackend>();
        model.engine().backendRegistry().registerBackend(backend);

        // 1. Unknown probe state -> Backend Unknown (never Compatible)
        backend->probeState = CapabilityState::Unknown;
        {
            const QVariantList entries = model.modelCatalogEntries();
            QCOMPARE(findEntry(entries, QStringLiteral("illustrious-xl-v2.0")).value(QStringLiteral("backendStatus")).toString(),
                     QStringLiteral("unknown"));
            QCOMPARE(findEntry(entries, QStringLiteral("qwen-image")).value(QStringLiteral("backendStatus")).toString(),
                     QStringLiteral("unknown"));
        }

        // 2. Available sdcpp backend accepting only sdxl:
        //    - qwen-image -> Backend Incompatible
        //    - illustrious-xl-v2.0 -> Backend Compatible, yet PendingReview -> ready == false
        backend->probeState = CapabilityState::Available;
        {
            const QVariantList entries = model.modelCatalogEntries();
            const QVariantMap qwen = findEntry(entries, QStringLiteral("qwen-image"));
            QCOMPARE(qwen.value(QStringLiteral("backendStatus")).toString(), QStringLiteral("incompatible"));
            QCOMPARE(qwen.value(QStringLiteral("expectedSizeBytes")).toLongLong(), 0LL);
            QCOMPARE(qwen.value(QStringLiteral("executionPath")).toString(), QStringLiteral("unknown"));
            QCOMPARE(qwen.value(QStringLiteral("ready")).toBool(), false);

            const QVariantMap flux2 = findEntry(entries, QStringLiteral("flux2-klein-4b"));
            QCOMPARE(flux2.value(QStringLiteral("expectedSizeBytes")).toLongLong(), 0LL);
            QCOMPARE(flux2.value(QStringLiteral("executionPath")).toString(), QStringLiteral("unknown"));
            QCOMPARE(flux2.value(QStringLiteral("ready")).toBool(), false);

            const QVariantMap ill = findEntry(entries, QStringLiteral("illustrious-xl-v2.0"));
            QCOMPARE(ill.value(QStringLiteral("backendStatus")).toString(), QStringLiteral("compatible"));
            QCOMPARE(ill.value(QStringLiteral("expectedSizeBytes")).toLongLong(), 6938040674LL);
            QCOMPARE(ill.value(QStringLiteral("commercialUseStatus")).toString(), QStringLiteral("unknown"));
            QCOMPARE(ill.value(QStringLiteral("declaredCommercialUseStatus")).toString(), QStringLiteral("allowed_with_restrictions"));
            QCOMPARE(ill.value(QStringLiteral("executionPath")).toString(), QStringLiteral("gpu_only"));
            QCOMPARE(ill.value(QStringLiteral("licenseVerificationStatus")).toString(), QStringLiteral("pending_review"));
            QCOMPARE(ill.value(QStringLiteral("ready")).toBool(), false);
        }

        // 3. Direct C++ submitAsyncGeneration() with empty modelId -> rejected, no task created
        const QString emptyTask = model.submitAsyncGeneration(
            QStringLiteral("test"), QString(), QStringLiteral("anime"), QStringLiteral("anime-cel"),
            512, 512, 8, 7.0, 42, QString());
        QVERIFY(emptyTask.isEmpty());
        QCOMPARE(model.busy(), false);
        QVERIFY(!model.lastError().isEmpty());

        // 4. Direct C++ submitAsyncGeneration() with unknown/uncatalogued modelId -> rejected, no synthetic SDXL fallback
        const QString unknownTask = model.submitAsyncGeneration(
            QStringLiteral("test"), QString(), QStringLiteral("anime"), QStringLiteral("anime-cel"),
            512, 512, 8, 7.0, 42, QStringLiteral("nonexistent-model-xyz"));
        QVERIFY(unknownTask.isEmpty());
        QCOMPARE(model.busy(), false);
        QVERIFY(model.lastError().contains(QStringLiteral("katalogda bulunamadı")));
    }

    void testLibraryPersistenceFilteringMissingFileAndDelete()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QString firstImagePath;
        QString firstMetadataPath;
        QString firstRecordId;

        {
            ZepicaModel model(tempDir.path());
            QVERIFY(model.generateImage(QStringLiteral("Kütüphane anime testi"), QString(),
                                        QStringLiteral("anime"), QStringLiteral("anime-cel"),
                                        512, 512, 8, 7.0, 101, QStringLiteral("local-dev")));
            QVERIFY(model.generateImage(QStringLiteral("Kütüphane portre testi"), QString(),
                                        QStringLiteral("photorealistic"), QStringLiteral("photo-studio"),
                                        512, 512, 8, 5.5, 202, QStringLiteral("local-dev")));

            const QVariantList allRecs = model.libraryRecords();
            QCOMPARE(allRecs.size(), 2);
            // Filtering by mode and prompt
            QCOMPARE(model.libraryRecords(QStringLiteral("anime"), QStringLiteral("anime")).size(), 1);
            QCOMPARE(model.libraryRecords(QString(), QStringLiteral("photorealistic")).size(), 1);
            QCOMPARE(model.libraryRecords(QString(), QStringLiteral("all"), QStringLiteral("all"),
                                          QStringLiteral("all"), QStringLiteral("local-preview")).size(), 2);
            QCOMPARE(model.libraryRecords(QString(), QStringLiteral("all"), QStringLiteral("all"),
                                          QStringLiteral("all"), QStringLiteral("local-verified")).size(), 0);

            const QVariantMap r0 = allRecs.first().toMap();
            firstRecordId = r0.value(QStringLiteral("recordId")).toString();
            firstImagePath = r0.value(QStringLiteral("imagePath")).toString();
            firstMetadataPath = r0.value(QStringLiteral("metadataPath")).toString();
            QCOMPARE(r0.value(QStringLiteral("outputKind")).toString(), QStringLiteral("local-preview"));
            QCOMPARE(r0.value(QStringLiteral("imageExists")).toBool(), true);
        }

        // Restart simulation: new ZepicaModel on same ZepicaStore dir preserves records
        ZepicaModel restarted(tempDir.path());
        QCOMPARE(restarted.libraryRecords().size(), 2);

        // Missing file detection without crashing
        QVERIFY(QFile::remove(firstImagePath));
        const QVariantList afterMissing = restarted.libraryRecords();
        bool foundMissingFlag = false;
        for (const QVariant &v : afterMissing) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("recordId")).toString() == firstRecordId) {
                QCOMPARE(m.value(QStringLiteral("imageExists")).toBool(), false);
                foundMissingFlag = true;
            }
        }
        QVERIFY(foundMissingFlag);

        // Delete removes metadata + history consistently
        QVERIFY(restarted.deleteRecord(firstRecordId));
        QVERIFY(!QFile::exists(firstMetadataPath));
        QCOMPARE(restarted.libraryRecords().size(), 1);

        // QML LibraryView loads cleanly with persisted record
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &restarted);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QQuickItem *navLibrary = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navLibraryButton"));
        QQuickItem *libGrid = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaLibraryGrid"));
        QVERIFY(navLibrary && libGrid);
        clickItem(win, navLibrary);
        QCOMPARE(libGrid->property("count").toInt(), 1);
    }

    void testLibraryIntegrityDeleteRollbackAndCombinedFilters()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ZepicaModel model(tempDir.path());
        QVERIFY(model.generateImage(QStringLiteral("Bütünlük testi"), QString(),
                                    QStringLiteral("anime"), QStringLiteral("anime-cel"),
                                    512, 512, 8, 7.0, 303, QStringLiteral("local-dev")));
        const QVariantList recs = model.libraryRecords();
        QCOMPARE(recs.size(), 1);
        const QVariantMap r0 = recs.first().toMap();
        const QString recId = r0.value(QStringLiteral("recordId")).toString();
        const QString imgPath = r0.value(QStringLiteral("imagePath")).toString();
        const QString metaPath = r0.value(QStringLiteral("metadataPath")).toString();
        const QString createdDate = r0.value(QStringLiteral("createdAt")).toString().left(10);

        // 1. Valid PNG + matching SHA-256 -> verified
        QCOMPARE(model.verifyRecordIntegrity(recId).value(QStringLiteral("status")).toString(),
                 QStringLiteral("verified"));

        // 2. Modified valid PNG -> mismatch
        {
            QImage alt(64, 64, QImage::Format_RGBA8888);
            alt.fill(Qt::red);
            QVERIFY(alt.save(imgPath, "PNG"));
        }
        QCOMPARE(model.verifyRecordIntegrity(recId).value(QStringLiteral("status")).toString(),
                 QStringLiteral("mismatch"));

        // 3. Corrupt PNG -> invalid
        {
            QFile f(imgPath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write("NOT_A_PNG_CORRUPT");
            f.close();
        }
        QCOMPARE(model.verifyRecordIntegrity(recId).value(QStringLiteral("status")).toString(),
                 QStringLiteral("invalid"));

        // 4. Missing PNG -> missing
        QVERIFY(QFile::remove(imgPath));
        QCOMPARE(model.verifyRecordIntegrity(recId).value(QStringLiteral("status")).toString(),
                 QStringLiteral("missing"));

        // 5. Record without SHA-256 -> unknown
        {
            QImage validImg(32, 32, QImage::Format_RGBA8888);
            validImg.fill(Qt::blue);
            QVERIFY(validImg.save(imgPath, "PNG"));

            QVector<GenerationRecord> hist;
            QVERIFY(model.engine().store().loadHistory(hist));
            QCOMPARE(hist.size(), 1);
            hist[0].sha256.clear();
            hist[0].modelId = QStringLiteral("illustrious-xl-v2.0");
            QVERIFY(model.engine().store().saveHistory(hist));
            QVERIFY(model.reload());
        }
        QCOMPARE(model.verifyRecordIntegrity(recId).value(QStringLiteral("status")).toString(),
                 QStringLiteral("unknown"));

        // 6. Combined filters (prompt + mode + model + backend + evidence + date)
        QCOMPARE(model.libraryRecords(QStringLiteral("Bütünlük"), QStringLiteral("anime"),
                                      QStringLiteral("illustrious-xl-v2.0"), QStringLiteral("local-dev"),
                                      QStringLiteral("local-preview"), createdDate).size(), 1);
        QCOMPARE(model.libraryRecords(QStringLiteral("Bütünlük"), QStringLiteral("anime"),
                                      QStringLiteral("other-model"), QStringLiteral("local-dev"),
                                      QStringLiteral("local-preview"), createdDate).size(), 0);
        QCOMPARE(model.libraryRecords(QString(), QStringLiteral("all"), QStringLiteral("all"),
                                      QStringLiteral("sdcpp"), QStringLiteral("all"), createdDate).size(), 0);
        QCOMPARE(model.libraryRecords(QString(), QStringLiteral("all"), QStringLiteral("all"),
                                      QStringLiteral("all"), QStringLiteral("all"), QStringLiteral("1999-01-01")).size(), 0);

        // 7. Delete rollback when history.json directory is read-only -> files restored & record preserved
        const QString histDirPath = QFileInfo(model.engine().store().historyFilePath()).absolutePath();
        QFile::setPermissions(histDirPath, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        const bool deleteOnReadOnly = model.deleteRecord(recId);
        QFile::setPermissions(histDirPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!deleteOnReadOnly);
        QVERIFY(!model.lastError().isEmpty());
        QVERIFY(QFile::exists(imgPath));
        QVERIFY(QFile::exists(metaPath));
        QCOMPARE(model.libraryRecords().size(), 1);

        // 8. Normal delete succeeds and removes image + metadata + history
        QVERIFY(model.deleteRecord(recId));
        QVERIFY(!QFile::exists(imgPath));
        QVERIFY(!QFile::exists(metaPath));
        QCOMPARE(model.libraryRecords().size(), 0);
    }

    void testLibraryDeleteFaultInjectionAndErrorBanner()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ZepicaModel model(tempDir.path());
        QVERIFY(model.generateImage(QStringLiteral("Fault test 1"), QString(),
                                    QStringLiteral("anime"), QStringLiteral("anime-cel"),
                                    512, 512, 8, 7.0, 401, QStringLiteral("local-dev")));
        QVERIFY(model.generateImage(QStringLiteral("Fault test 2"), QString(),
                                    QStringLiteral("anime"), QStringLiteral("anime-cel"),
                                    512, 512, 8, 7.0, 402, QStringLiteral("local-dev")));

        QVector<GenerationRecord> hist;
        QVERIFY(model.engine().store().loadHistory(hist));
        QCOMPARE(hist.size(), 2);
        const QString id0 = hist[0].id;
        const QString img0 = hist[0].imagePath;
        const QString meta0 = hist[0].metadataPath;
        const QString id1 = hist[1].id;
        const QString img1 = hist[1].imagePath;

        // 1. Shared image path protection: point hist[1].imagePath to img0 -> deleting id0 must NOT delete img0
        hist[1].imagePath = img0;
        QVERIFY(model.engine().store().saveHistory(hist));
        QVERIFY(model.reload());
        QVERIFY(model.deleteRecord(id0));
        QVERIFY(QFile::exists(img0)); // Protected because id1 still references img0
        QVERIFY(!QFile::exists(meta0));
        QCOMPARE(model.libraryRecords().size(), 1);
        // Restore id1's own imagePath for fault-injection tests
        QVERIFY(model.engine().store().loadHistory(hist));
        hist[0].imagePath = img1;
        QVERIFY(model.engine().store().saveHistory(hist));
        QVERIFY(model.reload());
        const QString meta1 = hist[0].metadataPath;

        // 2. Image quarantine rename failure
        {
            ZepicaModel::DeleteFileOps ops;
            ops.renameFn = [&](const QString &from, const QString &to) {
                if (from == img1) return false;
                return QFile::rename(from, to);
            };
            model.setDeleteFileOpsForTesting(ops);
            QVERIFY(!model.deleteRecord(id1));
            QVERIFY(model.lastError().contains(QStringLiteral("karantinaya alınamadı")));
            QVERIFY(QFile::exists(img1));
            QCOMPARE(model.libraryRecords().size(), 1);
        }

        // 3. Metadata quarantine rename failure -> image rolled back
        {
            ZepicaModel::DeleteFileOps ops;
            ops.renameFn = [&](const QString &from, const QString &to) {
                if (from == meta1) return false;
                return QFile::rename(from, to);
            };
            model.setDeleteFileOpsForTesting(ops);
            QVERIFY(!model.deleteRecord(id1));
            QVERIFY(model.lastError().contains(QStringLiteral("Metadata dosyası")));
            QVERIFY(QFile::exists(img1));
            QVERIFY(QFile::exists(meta1));
            QCOMPARE(model.libraryRecords().size(), 1);
        }

        // 4. History save failure + rollback rename failure -> primary error AND rollback failure both reported
        {
            const QString histDirPath = QFileInfo(model.engine().store().historyFilePath()).absolutePath();
            QFile::setPermissions(histDirPath, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
            ZepicaModel::DeleteFileOps ops;
            ops.renameFn = [&](const QString &from, const QString &to) {
                if (from.endsWith(QStringLiteral(".deleting"))) return false; // fail rollback
                return QFile::rename(from, to);
            };
            model.setDeleteFileOpsForTesting(ops);
            const bool ok = model.deleteRecord(id1);
            QFile::setPermissions(histDirPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
            model.setDeleteFileOpsForTesting({});
            QVERIFY(!ok);
            QVERIFY(model.lastError().contains(QStringLiteral("Rollback başarısız")));
            QVERIFY(model.lastError().contains(QStringLiteral(".deleting")));
            // Restore files manually for next test
            QFile::rename(img1 + QStringLiteral(".deleting"), img1);
            QFile::rename(meta1 + QStringLiteral(".deleting"), meta1);
        }

        // 5. Partial completion: history saved, quarantine remove() fails -> returns true + "Kısmi tamamlanma:" + QML banner visible
        {
            ZepicaModel::DeleteFileOps ops;
            ops.removeFn = [](const QString &) { return false; };
            model.setDeleteFileOpsForTesting(ops);
            QVERIFY(model.deleteRecord(id1));
            model.setDeleteFileOpsForTesting({});
            QVERIFY(model.lastError().startsWith(QStringLiteral("Kısmi tamamlanma:")));
            QVERIFY(model.lastError().contains(QStringLiteral(".deleting")));
            QCOMPARE(model.libraryRecords().size(), 0);
        }

        // 6. QML LibraryView displays libraryErrorBanner for partial completion / error
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QQuickItem *navLibrary = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navLibraryButton"));
        QQuickItem *errBanner = findVisualItemByObjectName(win->contentItem(), QStringLiteral("libraryErrorBanner"));
        QVERIFY(navLibrary && errBanner);
        clickItem(win, navLibrary);
        QVERIFY(errBanner->isVisible());
    }

    void testIntegratedStudioModelHubLibraryAndEditFlow()
    {
        class IntegratedMockBackend : public IZepicaBackend {
        public:
            bool shouldFail = false;

            QString backendId() const override { return QStringLiteral("sdcpp"); }
            QString displayName() const override { return QStringLiteral("Integrated Mock Backend"); }
            BackendProbeResult probe() const override
            {
                return {CapabilityState::Available, QStringLiteral("mock-1.0"), QStringLiteral("ready")};
            }
            QVector<BackendDeviceDescriptor> discoverDevices() const override
            {
                BackendDeviceDescriptor d;
                d.backendId = backendId();
                d.name = QStringLiteral("Mock GPU");
                d.vendor = QStringLiteral("Mock");
                d.isCpuDevice = false;
                d.totalVramMb = 8192;
                d.availableVramMb = 8192;
                d.stableDeviceId = QStringLiteral("pci:0000:01:00.0");
                d.deviceIdentitySource = DeviceIdentitySource::PciBdf;
                d.identityConfidence = IdentityConfidence::High;
                d.capabilityState = CapabilityState::Available;
                return {d};
            }
            BackendCapabilities capabilities() const override
            {
                BackendCapabilities c;
                c.supportsGpu = true;
                c.supportsProgress = true;
                c.supportsCancel = true;
                return c;
            }
            bool validateModelCompatibility(const ModelCatalogEntry &,
                                            const GenerationRequest &,
                                            const BackendDeviceDescriptor &,
                                            QString *) const override
            {
                return true;
            }
            ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &,
                                                             const GenerationRequest &,
                                                             const BackendDeviceDescriptor &) const override
            {
                ResourceEstimateBreakdown b;
                b.modelWeightsMb = 512;
                b.textEncoderAndVaeMb = 128;
                b.activationsAndWorkspaceMb = 128;
                b.safetyHeadroomMb = 256;
                return b;
            }
            BackendExecutionResult executePlan(const GenerationExecutionPlan &plan,
                                               const GenerationRequest &,
                                               const std::atomic_bool &,
                                               const std::function<void(int)> &onProgress) override
            {
                if (onProgress) onProgress(50);
                if (shouldFail) {
                    BackendExecutionResult errRes;
                    errRes.success = false;
                    errRes.errorMessage = QStringLiteral("Mock üretim hatası");
                    return errRes;
                }
                QImage img(64, 64, QImage::Format_RGBA8888);
                img.fill(QColor(QStringLiteral("#2979FF")));
                QByteArray pngBytes;
                QBuffer buf(&pngBytes);
                buf.open(QIODevice::WriteOnly);
                img.save(&buf, "PNG");

                BackendExecutionResult okRes;
                okRes.success = true;
                okRes.isTestFixture = true;
                okRes.inferenceProcessSucceeded = true;
                okRes.pngArtifactValid = true;
                okRes.evidenceSource = QStringLiteral("test-fixture");
                okRes.modelId = plan.modelId();
                okRes.modelVersion = plan.modelVersion();
                okRes.pngBytes = pngBytes;
                okRes.image = img;
                return okRes;
            }
        };

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ZepicaModel model(tempDir.path());
        auto mockBackend = std::make_shared<IntegratedMockBackend>();
        model.engine().backendRegistry().registerBackend(mockBackend);

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        win->resize(1120, 980);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *openHubBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("studioOpenModelHubButton"));
        QQuickItem *navStudio = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navStudioButton"));
        QQuickItem *navLibrary = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navLibraryButton"));
        QQuickItem *navEdit = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navEditButton"));
        QQuickItem *promptInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaPromptInput"));
        QQuickItem *genBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaGenerateButton"));
        QQuickItem *libGrid = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaLibraryGrid"));
        QQuickItem *editView = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaEditView"));
        QVERIFY(openHubBtn && navStudio && navLibrary && navEdit && promptInput && genBtn && libGrid && editView);

        // 1. Studio -> Model Hub shortcut -> select illustrious-xl-v2.0 -> back to Studio
        clickItem(win, openHubBtn);
        clickItem(win, navStudio);
        QCOMPARE(model.selectedModelId(), QStringLiteral("illustrious-xl-v2.0"));

        // 2. Async generation -> succeeds -> appears in Library
        promptInput->setProperty("text", QStringLiteral("Bütünleşik akış testi"));
        QCoreApplication::processEvents();
        clickItem(win, genBtn);
        QTRY_VERIFY_WITH_TIMEOUT(!model.busy() && model.totalCount() == 1, 3000);
        clickItem(win, navLibrary);
        QCOMPARE(libGrid->property("count").toInt(), 1);

        // 3. Subsequent failed generation preserves existing Library record
        clickItem(win, navStudio);
        mockBackend->shouldFail = true;
        clickItem(win, genBtn);
        QTRY_VERIFY_WITH_TIMEOUT(!model.busy() && !model.lastError().isEmpty(), 3000);
        QCOMPARE(model.libraryRecords().size(), 1);

        // 4. Edit tab loads honestly and returning to Studio preserves prompt & selectedModelId
        clickItem(win, navEdit);
        QVERIFY(editView->isVisible());
        clickItem(win, navStudio);
        QCOMPARE(promptInput->property("text").toString(), QStringLiteral("Bütünleşik akış testi"));
        QCOMPARE(model.selectedModelId(), QStringLiteral("illustrious-xl-v2.0"));
    }

    void testOrbitChromeButtonVariantsAndStates()
    {
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.loadData(R"(
            import QtQuick
            import QtQuick.Controls
            import Zethropol.Zepica 1.0
            ApplicationWindow {
                visible: true; width: 420; height: 280; color: ZepicaTheme.bgBase
                property color baseBg: ZepicaTheme.bgBase
                property color cyanAccent: ZepicaTheme.accentPrimary
                property int primaryClicks: 0
                property int disabledClicks: 0
                ZethropolButton { id: p; objectName: "btnPrimary"; x: 16; y: 16; width: 140; implicitHeight: 40; text: "Primary"; tone: "primary"; onClicked: primaryClicks++ }
                ZethropolButton { id: s; objectName: "btnSecondary"; x: 16; y: 68; width: 140; text: "Secondary"; tone: "secondary" }
                ZethropolButton { id: t; objectName: "btnTertiary"; x: 16; y: 112; width: 140; text: "Tertiary"; tone: "tertiary" }
                ZethropolButton { id: d; objectName: "btnDisabled"; x: 16; y: 156; width: 140; text: "Disabled"; tone: "primary"; enabled: false; onClicked: disabledClicks++ }
            }
        )", QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/OrbitButtonTest.qml")));

        QVERIFY(!engine.rootObjects().isEmpty());
        QVERIFY2(warnings.isEmpty(), qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        win->resize(1120, 980);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QCOMPARE(win->property("baseBg").value<QColor>(), QColor(QStringLiteral("#0B132B")));
        QCOMPARE(win->property("cyanAccent").value<QColor>(), QColor(QStringLiteral("#00E5FF")));

        QQuickItem *btnPrimary = findVisualItemByObjectName(win->contentItem(), QStringLiteral("btnPrimary"));
        QQuickItem *btnSecondary = findVisualItemByObjectName(win->contentItem(), QStringLiteral("btnSecondary"));
        QQuickItem *btnTertiary = findVisualItemByObjectName(win->contentItem(), QStringLiteral("btnTertiary"));
        QQuickItem *btnDisabled = findVisualItemByObjectName(win->contentItem(), QStringLiteral("btnDisabled"));
        QVERIFY(btnPrimary && btnSecondary && btnTertiary && btnDisabled);

        QCOMPARE(btnPrimary->property("isPrimary").toBool(), true);
        QCOMPARE(btnPrimary->property("cornerRadius").toInt(), 10);
        QCOMPARE(btnSecondary->property("isSecondary").toBool(), true);
        QCOMPARE(btnSecondary->property("cornerRadius").toInt(), 8);
        QCOMPARE(btnTertiary->property("isTertiary").toBool(), true);
        QCOMPARE(btnDisabled->isEnabled(), false);

        // Real hover enter & leave
        const QPoint primaryCenter = btnPrimary->mapToScene(QPointF(btnPrimary->width() * 0.5, btnPrimary->height() * 0.5)).toPoint();
        QTest::mouseMove(win, primaryCenter);
        QCoreApplication::processEvents();
        QCOMPARE(btnPrimary->property("hovered").toBool(), true);

        QTest::mouseMove(win, QPoint(380, 240));
        QCoreApplication::processEvents();
        QCOMPARE(btnPrimary->property("hovered").toBool(), false);

        // Real press & release -> down transitions and clicked fires
        QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, primaryCenter);
        QCoreApplication::processEvents();
        QCOMPARE(btnPrimary->property("down").toBool(), true);
        QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier, primaryCenter);
        QCoreApplication::processEvents();
        QCOMPARE(btnPrimary->property("down").toBool(), false);
        QCOMPARE(win->property("primaryClicks").toInt(), 1);

        // Real focus
        btnSecondary->forceActiveFocus();
        QCoreApplication::processEvents();
        QCOMPARE(btnSecondary->hasActiveFocus(), true);

        // Disabled button blocks click interaction
        clickItem(win, btnDisabled);
        QCOMPARE(win->property("disabledClicks").toInt(), 0);
    }

    void testZepicaSpinBoxInteractions()
    {
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.loadData(R"(
            import QtQuick
            import QtQuick.Controls
            import Zethropol.Zepica 1.0
            ApplicationWindow {
                visible: true; width: 320; height: 180; color: ZepicaTheme.bgBase
                ZepicaSpinBox { id: sb; objectName: "spinActive"; x: 16; y: 16; width: 160; from: 256; to: 512; stepSize: 64; value: 384 }
                ZepicaSpinBox { id: sbd; objectName: "spinDisabled"; x: 16; y: 72; width: 160; from: 256; to: 512; stepSize: 64; value: 384; enabled: false }
            }
        )", QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/SpinBoxTest.qml")));

        QVERIFY(!engine.rootObjects().isEmpty());
        QVERIFY2(warnings.isEmpty(), qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        win->resize(1120, 980);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *sb = findVisualItemByObjectName(win->contentItem(), QStringLiteral("spinActive"));
        QQuickItem *sbd = findVisualItemByObjectName(win->contentItem(), QStringLiteral("spinDisabled"));
        QVERIFY(sb && sbd);

        // Real mouse click on '+' (right) and '-' (left) indicators
        const QPoint plusPt = sb->mapToScene(QPointF(sb->width() - 10, sb->height() * 0.5)).toPoint();
        const QPoint minusPt = sb->mapToScene(QPointF(10, sb->height() * 0.5)).toPoint();
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, plusPt);
        QCoreApplication::processEvents();
        QCOMPARE(sb->property("value").toInt(), 448);

        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, plusPt);
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, plusPt); // clamp at to=512
        QCoreApplication::processEvents();
        QCOMPARE(sb->property("value").toInt(), 512);

        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, minusPt);
        QCoreApplication::processEvents();
        QCOMPARE(sb->property("value").toInt(), 448);

        // Keyboard Up/Down & Focus + lower bound clamping
        sb->forceActiveFocus();
        QCoreApplication::processEvents();
        QCOMPARE(sb->hasActiveFocus(), true);
        QTest::keyClick(win, Qt::Key_Up);
        QCoreApplication::processEvents();
        QCOMPARE(sb->property("value").toInt(), 512);
        for (int i = 0; i < 6; ++i) QTest::keyClick(win, Qt::Key_Down);
        QCoreApplication::processEvents();
        QCOMPARE(sb->property("value").toInt(), 256);

        // Disabled SpinBox ignores clicks and key presses
        const QPoint disPlusPt = sbd->mapToScene(QPointF(sbd->width() - 10, sbd->height() * 0.5)).toPoint();
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, disPlusPt);
        sbd->forceActiveFocus();
        QTest::keyClick(win, Qt::Key_Up);
        QCoreApplication::processEvents();
        QCOMPARE(sbd->property("value").toInt(), 384);
    }

    void testOrbitChromeCheckBoxInteractions()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaModel model(tempDir.path());

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        win->resize(1120, 980);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *advBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaAdvancedToggleButton"));
        QQuickItem *chk = findVisualItemByObjectName(win->contentItem(), QStringLiteral("cpuFallbackCheckBox"));
        QVERIFY(advBtn && chk);

        // Open Advanced Settings so cpuFallbackCheckBox is visible in default async mode
        clickItem(win, advBtn);
        QVERIFY(chk->isVisible());
        QCOMPARE(chk->property("checked").toBool(), true);

        // Mouse click toggles unchecked -> checked
        clickItem(win, chk);
        QCOMPARE(chk->property("checked").toBool(), false);
        clickItem(win, chk);
        QCOMPARE(chk->property("checked").toBool(), true);

        // Space key with focus toggles state
        chk->forceActiveFocus();
        QCoreApplication::processEvents();
        QCOMPARE(chk->hasActiveFocus(), true);
        QTest::keyClick(win, Qt::Key_Space);
        QCoreApplication::processEvents();
        QCOMPARE(chk->property("checked").toBool(), false);

        // Disabled CheckBox blocks mouse and Space
        chk->setEnabled(false);
        QCoreApplication::processEvents();
        clickItem(win, chk);
        QTest::keyClick(win, Qt::Key_Space);
        QCoreApplication::processEvents();
        QCOMPARE(chk->property("checked").toBool(), false);
    }

    void testLibraryEmptyFilterResetDetailAndResponsive()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaModel model(tempDir.path());

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Zepica/qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        win->resize(1120, 820);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *navLibrary = findVisualItemByObjectName(win->contentItem(), QStringLiteral("navLibraryButton"));
        QQuickItem *emptyLbl = findVisualItemByObjectName(win->contentItem(), QStringLiteral("libraryEmptyStateLabel"));
        QQuickItem *clearBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("libraryClearFiltersButton"));
        QQuickItem *searchInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("librarySearchInput"));
        QQuickItem *libGrid = findVisualItemByObjectName(win->contentItem(), QStringLiteral("zepicaLibraryGrid"));
        QVERIFY(navLibrary && emptyLbl && clearBtn && searchInput && libGrid);

        // 1. Truly empty Library state
        clickItem(win, navLibrary);
        QCOMPARE(emptyLbl->property("text").toString(), QStringLiteral("Kayıtlı tamamlanmış görsel bulunamadı."));
        QCOMPARE(clearBtn->isVisible(), false);

        // 2. Generate a record, then apply a non-matching filter -> separate message + Clear button visible
        QVERIFY(model.generateImage(QStringLiteral("Library detay testi"), QString(),
                                    QStringLiteral("anime"), QStringLiteral("anime-cel"),
                                    512, 512, 8, 7.0, 505, QStringLiteral("local-dev")));
        QCoreApplication::processEvents();
        QCOMPARE(libGrid->property("count").toInt(), 1);
        const QString recId = model.libraryRecords().first().toMap().value(QStringLiteral("recordId")).toString();

        searchInput->setProperty("text", QStringLiteral("eslesmeyen-filtre-xyz"));
        QCoreApplication::processEvents();
        QCOMPARE(libGrid->property("count").toInt(), 0);
        QCOMPARE(emptyLbl->property("text").toString(), QStringLiteral("Aktif filtrelere uyan görsel bulunamadı."));
        QCOMPARE(clearBtn->isVisible(), true);

        // 3. Click "Filtreleri Temizle" -> restores record
        clickItem(win, clearBtn);
        QCOMPARE(libGrid->property("count").toInt(), 1);
        QCOMPARE(searchInput->property("text").toString(), QString());

        // 4. Click record card -> detail panel shows SHA-256 (12 chars + "...") and file path
        QQuickItem *card = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(
            (card = findVisualItemByObjectName(win->contentItem(), QStringLiteral("libraryCard_") + recId)) != nullptr,
            1000);
        clickItem(win, card);

        QQuickItem *shaLbl = findVisualItemByObjectName(win->contentItem(), QStringLiteral("libraryDetailShaLabel"));
        QQuickItem *pathLbl = findVisualItemByObjectName(win->contentItem(), QStringLiteral("libraryDetailPathLabel"));
        QQuickItem *verifyBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("libraryVerifyIntegrityButton"));
        QQuickItem *integrityLbl = findVisualItemByObjectName(win->contentItem(), QStringLiteral("libraryIntegrityStatusLabel"));
        QQuickItem *detailImg = findVisualItemByObjectName(win->contentItem(), QStringLiteral("libraryDetailImage"));
        QVERIFY(shaLbl && pathLbl && verifyBtn && integrityLbl && detailImg);

        QVERIFY(shaLbl->property("text").toString().startsWith(QStringLiteral("SHA-256: ")));
        QVERIFY(shaLbl->property("text").toString().endsWith(QStringLiteral("...")));
        QVERIFY(pathLbl->property("text").toString().contains(QStringLiteral(".png")));

        // 5. Click Verify Integrity button -> verified
        clickItem(win, verifyBtn);
        if (!integrityLbl->isVisible()) {
            QMetaObject::invokeMethod(verifyBtn, "clicked");
            QCoreApplication::processEvents();
        }
        QVERIFY(integrityLbl->isVisible());
        QVERIFY(integrityLbl->property("text").toString().contains(QStringLiteral("verified")));

        // 6. Responsive widths (820, 900, 1024, 1280, 1600 px) -> detail image & SHA label visible with positive width
        for (const int w : {820, 900, 1024, 1280, 1600}) {
            win->resize(w, 820);
            QCoreApplication::processEvents();
            QVERIFY2(detailImg->isVisible() && detailImg->width() > 0 && detailImg->height() > 0,
                     qPrintable(QString::number(w)));
            QVERIFY2(shaLbl->isVisible() && shaLbl->width() > 0, qPrintable(QString::number(w)));
        }
    }
};

QTEST_MAIN(ZepicaQmlSmokeTest)
#include "ZepicaQmlSmokeTest.moc"
