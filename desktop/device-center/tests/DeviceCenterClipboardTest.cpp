#include "clipboard/ClipboardSyncManager.h"
#include "core/DeviceRegistry.h"
#include "transports/ConnectionManager.h"
#include "transports/IConnectionAdapter.h"

#include <QDir>
#include <QFile>
#include <QMimeData>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

namespace {

class StubClipboardAdapter : public IClipboardAdapter {
    Q_OBJECT
public:
    explicit StubClipboardAdapter(TransportType t, bool supported = true, QObject *parent = nullptr)
        : IClipboardAdapter(parent), m_transport(t), m_supported(supported) {}

    TransportType transportType() const noexcept override { return m_transport; }
    bool isSupported() const noexcept override { return m_supported; }

    ClipboardSendResult sendClipboardText(const QString &targetDeviceId,
                                          const QString &,
                                          const ClipboardPayload &payload) override
    {
        ClipboardSendResult res;
        res.deviceId = targetDeviceId;
        if (!m_supported) {
            res.ok = false;
            res.unsupported = true;
            res.errorMessage = QStringLiteral("Unsupported");
            return res;
        }
        m_sentPayloads.append(payload);
        res.ok = true;
        return res;
    }

    void cancelAll() override { ++m_cancelCount; }

    int sentCount() const { return m_sentPayloads.size(); }
    int cancelCount() const { return m_cancelCount; }
    ClipboardPayload lastSent() const { return m_sentPayloads.isEmpty() ? ClipboardPayload{} : m_sentPayloads.last(); }

private:
    TransportType m_transport;
    bool m_supported = true;
    QList<ClipboardPayload> m_sentPayloads;
    int m_cancelCount = 0;
};

class OnlineDiscoveryAdapter : public IConnectionAdapter {
    Q_OBJECT
public:
    explicit OnlineDiscoveryAdapter(TransportType t, QObject *parent = nullptr)
        : IConnectionAdapter(parent), m_t(t) {}

    TransportType transportType() const noexcept override { return m_t; }
    AdapterState state() const noexcept override { return AdapterState::Available; }
    bool isBusy() const noexcept override { return false; }
    void startDiscovery(int) override
    {
        AdapterDiscoveryResult r;
        r.transport = m_t;
        r.adapterState = AdapterState::Available;
        r.endpoints = m_endpoints;
        emit discoveryFinished(r);
    }
    void cancel() override {}

    QList<DiscoveredEndpoint> m_endpoints;

private:
    TransportType m_t;
};

} // namespace

class DeviceCenterClipboardTest : public QObject {
    Q_OBJECT

private:
    static QString addDevice(DeviceRegistry &reg, const QString &name, TrustState trust,
                             bool clipPerm, TransportType tr, const QString &epId)
    {
        DeviceRecord d;
        d.displayName = name;
        d.trustState = trust;
        d.preferredTransport = tr;
        d.permissions.clipboardSync = clipPerm;
        DeviceConnectionInfo ci;
        ci.transport = tr;
        ci.transportDeviceId = epId;
        d.connections.append(ci);
        QString id;
        (void)reg.addDevice(d, &id);
        return id;
    }

    static void markOnline(ConnectionManager &conn, TransportType tr, const QString &epId)
    {
        auto *ad = new OnlineDiscoveryAdapter(tr, &conn);
        DiscoveredEndpoint ep;
        ep.transport = tr;
        ep.transportDeviceId = epId;
        ep.displayName = epId;
        ep.state = DiscoveredDeviceState::Online;
        ad->m_endpoints.append(ep);
        conn.registerAdapter(ad);
        conn.discoverTransport(tr, 1000);
    }

private slots:
    // 1, 2, 3. Varsayılan kapalı durumda clipboard okunmaması; etkinleştirince açılması; kapatınca kapanması
    void testDefaultDisabledAndListenerLifecycle()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        const QString devId = addDevice(reg, QStringLiteral("Dev1"), TrustState::Trusted, true,
                                        TransportType::KdeConnect, QStringLiteral("ep-1"));
        markOnline(conn, TransportType::KdeConnect, QStringLiteral("ep-1"));

        ClipboardSyncManager mgr(&reg, &conn);
        StubClipboardAdapter adapter(TransportType::KdeConnect, true);
        mgr.registerAdapter(&adapter);
        mgr.setTargetDeviceEnabled(devId, true);

        // Default OFF: listener MUST NOT be connected and local MIME must NOT be sent
        QVERIFY(!mgr.isEnabled());
        QVERIFY(!mgr.isListeningClipboard());
        QMimeData mime;
        mime.setText(QStringLiteral("secret-while-off"));
        QVERIFY(mgr.handleLocalMimeData(&mime).isEmpty());
        QCOMPARE(adapter.sentCount(), 0);

        // Enable => listener connects
        mgr.setEnabled(true);
        QVERIFY(mgr.isListeningClipboard());

        // Disable => listener disconnects & cancels pending operations
        mgr.setEnabled(false);
        QVERIFY(!mgr.isListeningClipboard());
        QVERIFY(adapter.cancelCount() >= 1);
    }

    // 4, 5, 6, 7. Trusted, ClipboardSync izni, çevrimdışı ve desteklenmeyen adaptör kontrolleri
    void testTrustPermissionOnlineAndUnsupportedGuards()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);

        const QString idUntrusted = addDevice(reg, QStringLiteral("Untrusted"), TrustState::Untrusted, true,
                                              TransportType::KdeConnect, QStringLiteral("ep-u"));
        const QString idNoPerm = addDevice(reg, QStringLiteral("NoPerm"), TrustState::Trusted, false,
                                           TransportType::KdeConnect, QStringLiteral("ep-np"));
        const QString idOffline = addDevice(reg, QStringLiteral("Offline"), TrustState::Trusted, true,
                                            TransportType::KdeConnect, QStringLiteral("ep-off"));
        const QString idUnsupported = addDevice(reg, QStringLiteral("iOS"), TrustState::Trusted, true,
                                                TransportType::IosUsb, QStringLiteral("ep-ios"));

        auto *disc = new OnlineDiscoveryAdapter(TransportType::KdeConnect, &conn);
        for (const QString &epId : {QStringLiteral("ep-u"), QStringLiteral("ep-np")}) {
            DiscoveredEndpoint ep;
            ep.transport = TransportType::KdeConnect;
            ep.transportDeviceId = epId;
            ep.state = DiscoveredDeviceState::Online;
            disc->m_endpoints.append(ep);
        }
        conn.registerAdapter(disc);
        conn.discoverTransport(TransportType::KdeConnect, 1000);

        ClipboardSyncManager mgr(&reg, &conn);
        StubClipboardAdapter kdeAdapter(TransportType::KdeConnect, true);
        mgr.registerAdapter(&kdeAdapter);

        QString reason;
        QVERIFY(!mgr.isDeviceEligible(idUntrusted, &reason));
        QVERIFY(!mgr.isDeviceEligible(idNoPerm, &reason));
        QVERIFY(!mgr.isDeviceEligible(idOffline, &reason));
        QVERIFY(!mgr.isDeviceEligible(idUnsupported, &reason));
        QVERIFY(reason.contains(QStringLiteral("Desteklenmiyor")));
    }

    // 8 & 9. 256 KiB sınırı ve MIME türü kısıtlaması
    void testSizeLimitAndMimeRestriction()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        const QString devId = addDevice(reg, QStringLiteral("Dev1"), TrustState::Trusted, true,
                                        TransportType::KdeConnect, QStringLiteral("ep-1"));
        markOnline(conn, TransportType::KdeConnect, QStringLiteral("ep-1"));

        ClipboardSyncManager mgr(&reg, &conn);
        StubClipboardAdapter adapter(TransportType::KdeConnect, true);
        mgr.registerAdapter(&adapter);
        mgr.setTargetDeviceEnabled(devId, true);
        mgr.setEnabled(true);

        // Reject > 256 KiB
        QMimeData bigMime;
        bigMime.setText(QString(256 * 1024 + 10, QLatin1Char('A')));
        QVERIFY(mgr.handleLocalMimeData(&bigMime).isEmpty());
        QCOMPARE(adapter.sentCount(), 0);

        // Reject HTML
        QMimeData htmlMime;
        htmlMime.setHtml(QStringLiteral("<b>bold</b>"));
        QVERIFY(mgr.handleLocalMimeData(&htmlMime).isEmpty());
        QCOMPARE(adapter.sentCount(), 0);

        // Reject URLs/files
        QMimeData urlMime;
        urlMime.setUrls({QUrl::fromLocalFile(QStringLiteral("/tmp/a.txt"))});
        QVERIFY(mgr.handleLocalMimeData(&urlMime).isEmpty());
        QCOMPARE(adapter.sentCount(), 0);

        // Accept valid text/plain <= 256 KiB
        QMimeData okMime;
        okMime.setText(QStringLiteral("valid plain text"));
        const auto res = mgr.handleLocalMimeData(&okMime);
        QCOMPARE(res.size(), 1);
        QVERIFY(res.first().ok);
        QCOMPARE(adapter.sentCount(), 1);
    }

    // 10 & 11. SHA-256 echo suppression ve aynı changeId tekrarının engellenmesi
    void testEchoSuppressionAndChangeIdReplayPrevention()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        const QString devId = addDevice(reg, QStringLiteral("Dev1"), TrustState::Trusted, true,
                                        TransportType::KdeConnect, QStringLiteral("ep-1"));
        markOnline(conn, TransportType::KdeConnect, QStringLiteral("ep-1"));

        ClipboardSyncManager mgr(&reg, &conn);
        StubClipboardAdapter adapter(TransportType::KdeConnect, true);
        mgr.registerAdapter(&adapter);
        mgr.setTargetDeviceEnabled(devId, true);
        mgr.setEnabled(true);

        const QDateTime t0(QDate(2026, 12, 8), QTime(10, 0, 0), QTimeZone::utc());
        mgr.setClock([t0]() { return t0; });

        ClipboardPayload remote;
        remote.text = QStringLiteral("from-phone");
        remote.meta.originDeviceId = devId;
        remote.meta.changeId = QStringLiteral("chg-1");
        remote.meta.timestampUtc = t0;
        remote.meta.mimeType = QStringLiteral("text/plain");

        QVERIFY(mgr.handleRemotePayload(devId, remote));

        // Same changeId replayed => rejected & counted as suppressed loop
        QVERIFY(!mgr.handleRemotePayload(devId, remote));
        QVERIFY(mgr.suppressedLoopCount() >= 1);

        // Local echo of the exact remote content => suppressed, NOT re-broadcast!
        QMimeData echoMime;
        echoMime.setText(QStringLiteral("from-phone"));
        QVERIFY(mgr.handleLocalMimeData(&echoMime).isEmpty());
        QCOMPARE(adapter.sentCount(), 0);
    }

    // 12, 13, 14, 15. Saat farkı/çakışma koruması, kullanıcı onayı olmadan üzerine yazmama, kapanış iptali ve diske yazmama
    void testConflictProtectionShutdownCancelAndNoDiskPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        const QString devId = addDevice(reg, QStringLiteral("Dev1"), TrustState::Trusted, true,
                                        TransportType::KdeConnect, QStringLiteral("ep-1"));
        markOnline(conn, TransportType::KdeConnect, QStringLiteral("ep-1"));

        ClipboardSyncManager mgr(&reg, &conn);
        StubClipboardAdapter adapter(TransportType::KdeConnect, true);
        mgr.registerAdapter(&adapter);
        mgr.setTargetDeviceEnabled(devId, true);
        mgr.setEnabled(true);

        const QDateTime t0(QDate(2026, 12, 8), QTime(10, 0, 0), QTimeZone::utc());
        mgr.setClock([t0]() { return t0; });

        // Local change at t0
        QMimeData localMime;
        localMime.setText(QStringLiteral("TOP_SECRET_LOCAL_CLIPBOARD_TEXT"));
        QCOMPARE(mgr.handleLocalMimeData(&localMime).size(), 1);

        // Remote change within conflict window / skewed clock => MUST trigger conflict, NOT overwrite!
        ClipboardPayload remote;
        remote.text = QStringLiteral("REMOTE_CONFLICT_TEXT");
        remote.meta.originDeviceId = devId;
        remote.meta.changeId = QStringLiteral("chg-conflict");
        remote.meta.timestampUtc = t0.addSecs(-2); // clock skew
        remote.meta.mimeType = QStringLiteral("text/plain");

        QVERIFY(!mgr.handleRemotePayload(devId, remote));
        QVERIFY(mgr.hasConflict());

        // User chooses to keep local
        QVERIFY(mgr.resolveConflictKeepLocal());
        QVERIFY(!mgr.hasConflict());

        // Verify NO clipboard plaintext or hash was written anywhere in storage dir
        const QStringList files = QDir(dir.path()).entryList(QDir::Files);
        for (const QString &fname : files) {
            QFile f(dir.filePath(fname));
            if (f.open(QIODevice::ReadOnly)) {
                const QByteArray bytes = f.readAll();
                QVERIFY(!bytes.contains("TOP_SECRET_LOCAL_CLIPBOARD_TEXT"));
                QVERIFY(!bytes.contains("REMOTE_CONFLICT_TEXT"));
            }
        }

        // Shutdown cancels pending operations and disconnects listener
        mgr.cancelAll();
        QVERIFY(!mgr.isListeningClipboard());
        QVERIFY(adapter.cancelCount() >= 1);
    }
};

QTEST_MAIN(DeviceCenterClipboardTest)
#include "DeviceCenterClipboardTest.moc"
