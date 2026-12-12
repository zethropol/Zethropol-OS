#include "core/DeviceRegistry.h"
#include "core/PairingManager.h"
#include "transports/AdbAdapter.h"
#include "transports/ConnectionManager.h"
#include "transports/KdeConnectAdapter.h"
#include "transports/TailscaleAdapter.h"

#include <QDateTime>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

namespace {

/// Simulates an independent peer performing X25519 + HKDF-SHA256 key agreement
/// using ONLY public parameters (localPublicKey, sessionId, nonces, and optional manualCode).
struct PeerHandshakeResult {
    EphemeralKeyPair peerKp;
    DerivedSessionKeys keys;
    QString peerProof;
    QString expectedLocalProof;
};

PeerHandshakeResult runIndependentPeerHandshake(const PairingSession &s,
                                                const QString &peerIdentity,
                                                const QString &peerNonce,
                                                const QString &manualCode = QString())
{
    PeerHandshakeResult r;
    r.peerKp = PairingManager::generateX25519KeyPair();
    QByteArray shared = PairingManager::computeX25519SharedSecret(r.peerKp.privateKey, s.localPublicKey);
    r.keys = PairingManager::deriveSessionKeys(
        shared,
        s.sessionId,
        s.method,
        s.localPublicKey,
        r.peerKp.publicKey,
        s.localNonce,
        peerNonce,
        QStringLiteral("local-zethropol"),
        peerIdentity,
        manualCode);
    PairingManager::secureZero(shared);

    r.peerProof = PairingManager::computeChallengeProof(
        r.keys.authKey, s.sessionId, s.localNonce, peerNonce, peerIdentity, r.peerKp.publicKey);
    r.expectedLocalProof = PairingManager::computeChallengeProof(
        r.keys.authKey, s.sessionId, peerNonce, s.localNonce, QStringLiteral("local-zethropol"), s.localPublicKey);
    return r;
}

} // namespace

class DeviceCenterPairingTest : public QObject {
    Q_OBJECT

private slots:
    void qrKeyAgreementExpiryCancelAndReplay()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        PairingManager pm(&reg);

        QDateTime fakeNow = QDateTime::fromString(QStringLiteral("2026-12-07T18:00:00.000Z"), Qt::ISODateWithMs);
        pm.setClock([&]() { return fakeNow; });

        // 1. QR session carries ephemeral X25519 public key (pk) and NO private key / secret
        const PairingSession s = pm.startQrSession(QStringLiteral("Zethropol Masaüstü"), TransportType::KdeConnect, 120);
        QCOMPARE(s.localPublicKey.size(), 32);
        QVERIFY(s.qrPayload.contains(QStringLiteral("pk=")));
        QVERIFY(!s.qrPayload.contains(QStringLiteral("secret")));

        const QString peerNonce = QStringLiteral("peer_nonce_qr_01");
        const auto peer = runIndependentPeerHandshake(s, QStringLiteral("kde_peer_1"), peerNonce);

        QString localProof;
        QString localSas;
        QVERIFY(pm.verifyPeerMutualAuth(
            s.sessionId, QStringLiteral("kde_peer_1"), peer.peerKp.publicKey,
            peerNonce, peer.peerProof, &localProof, &localSas).isOk());
        // Both sides independently derived the EXACT same mutual proof and 6-digit SAS!
        QCOMPARE(localProof, peer.expectedLocalProof);
        QCOMPARE(localSas, peer.keys.sasCode);

        // Without SAS confirmation, even two-sided confirmation MUST NOT transition to Trusted!
        QVERIFY(pm.confirmLocal(s.sessionId).isOk());
        QCOMPARE(pm.finalizePairing(s.sessionId).code, DeviceErrorCode::AuthenticationFailed);

        // Wrong SAS rejected
        QCOMPARE(pm.confirmSasMatch(s.sessionId, QStringLiteral("000000") == localSas ? QStringLiteral("999999") : QStringLiteral("000000")).code,
                 DeviceErrorCode::AuthenticationFailed);

        // Correct SAS confirmed, still needs remote confirmation
        QVERIFY(pm.confirmSasMatch(s.sessionId, localSas).isOk());
        QCOMPARE(pm.finalizePairing(s.sessionId).code, DeviceErrorCode::InvalidArgument);

        // Two-sided confirmation + SAS -> Trusted
        QVERIFY(pm.confirmRemote(s.sessionId).isOk());
        QString pairedId;
        QVERIFY(pm.finalizePairing(s.sessionId, &pairedId).isOk());
        const auto rec = reg.findByDeviceId(pairedId);
        QVERIFY(rec.has_value());
        QCOMPARE(rec->trustState, TrustState::Trusted);
        QCOMPARE(rec->verifiedFingerprint, peer.keys.sessionFingerprint);

        // Replay of completed session MUST be rejected
        QCOMPARE(pm.finalizePairing(s.sessionId).code, DeviceErrorCode::ReplayDetected);

        // 2. Expired QR session
        const PairingSession sExp = pm.startQrSession(QStringLiteral("Zethropol"), TransportType::KdeConnect, 60);
        fakeNow = fakeNow.addSecs(61);
        QCOMPARE(pm.confirmLocal(sExp.sessionId).code, DeviceErrorCode::SessionExpired);

        // 3. Cancelled QR session
        const PairingSession sCan = pm.startQrSession(QStringLiteral("Zethropol"), TransportType::KdeConnect, 120);
        QVERIFY(pm.cancelSession(sCan.sessionId).isOk());
        QCOMPARE(pm.confirmLocal(sCan.sessionId).code, DeviceErrorCode::InvalidArgument);
    }

    void lanKeyAgreementMitmRejectionAndNetworkChange()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        PairingManager pm(&reg);

        DiscoveredEndpoint ep;
        ep.transport = TransportType::KdeConnect;
        ep.transportDeviceId = QStringLiteral("lan_dev_1");
        ep.displayName = QStringLiteral("Galaxy A04s");
        ep.endpointLabel = QStringLiteral("KDE Connect LAN");

        // Network change aborts active LAN session
        const PairingSession sAbort = pm.startLanSession(ep);
        pm.handleNetworkChange();
        QCOMPARE(pm.confirmLocal(sAbort.sessionId).code, DeviceErrorCode::InvalidArgument);

        // MITM simulation: attacker substitutes their own X25519 public key
        const PairingSession sMitm = pm.startLanSession(ep);
        const auto realPeer = runIndependentPeerHandshake(sMitm, ep.transportDeviceId, QStringLiteral("lan_n1"));
        const EphemeralKeyPair attackerKp = PairingManager::generateX25519KeyPair();

        // 1) Submitting real peer's proof with attacker's public key -> AuthenticationFailed
        QCOMPARE(pm.verifyPeerMutualAuth(
            sMitm.sessionId, ep.transportDeviceId, attackerKp.publicKey,
            QStringLiteral("lan_n1"), realPeer.peerProof).code,
            DeviceErrorCode::AuthenticationFailed);

        // 2) Even if attacker completes their own handshake, their SAS diverges from real peer's SAS!
        QByteArray attackerShared = PairingManager::computeX25519SharedSecret(attackerKp.privateKey, sMitm.localPublicKey);
        const DerivedSessionKeys attackerKeys = PairingManager::deriveSessionKeys(
            attackerShared, sMitm.sessionId, sMitm.method, sMitm.localPublicKey, attackerKp.publicKey,
            sMitm.localNonce, QStringLiteral("lan_n2"), QStringLiteral("local-zethropol"), ep.transportDeviceId);
        PairingManager::secureZero(attackerShared);
        QVERIFY(attackerKeys.sasCode != realPeer.keys.sasCode);

        // Genuine LAN handshake succeeds
        const PairingSession sOk = pm.startLanSession(ep);
        const auto peerOk = runIndependentPeerHandshake(sOk, ep.transportDeviceId, QStringLiteral("lan_ok"));
        QString localSas;
        QVERIFY(pm.verifyPeerMutualAuth(
            sOk.sessionId, ep.transportDeviceId, peerOk.peerKp.publicKey,
            QStringLiteral("lan_ok"), peerOk.peerProof, nullptr, &localSas).isOk());
        QCOMPARE(localSas, peerOk.keys.sasCode);
        QVERIFY(pm.confirmSasMatch(sOk.sessionId, localSas).isOk());
        QVERIFY(pm.confirmLocal(sOk.sessionId).isOk());
        QVERIFY(pm.confirmRemote(sOk.sessionId).isOk());
        QString pairedId;
        QVERIFY(pm.finalizePairing(sOk.sessionId, &pairedId).isOk());
        QCOMPARE(reg.findByDeviceId(pairedId)->trustState, TrustState::Trusted);
    }

    void manualCodeKeyAgreementOfflineGuessProtectionAndRateLimit()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        PairingManager pm(&reg);

        // 1. Rate-limiting on wrong manual codes (5 failures -> RateLimited)
        const PairingSession sRate = pm.startManualCodeSession(QStringLiteral("Phone"), TransportType::Tailscale);
        for (int i = 0; i < 4; ++i) {
            QCOMPARE(pm.verifyManualCode(sRate.sessionId, QStringLiteral("0000-0000")).code,
                     DeviceErrorCode::AuthenticationFailed);
        }
        QCOMPARE(pm.verifyManualCode(sRate.sessionId, QStringLiteral("0000-0000")).code,
                 DeviceErrorCode::RateLimited);
        QCOMPARE(pm.verifyManualCode(sRate.sessionId, sRate.manualCodeDisplay).code,
                 DeviceErrorCode::RateLimited);

        // 2. Manual code is bound with X25519 shared secret via HKDF-SHA256:
        //    A passive eavesdropper who guesses the manual code WITHOUT the X25519 shared secret
        //    cannot compute a valid proof.
        const PairingSession s = pm.startManualCodeSession(
            QStringLiteral("Tablet"), TransportType::Tailscale, QStringLiteral("100.68.3.98"));
        QVERIFY(pm.verifyManualCode(s.sessionId, s.manualCodeDisplay).isOk());

        const auto peer = runIndependentPeerHandshake(
            s, QStringLiteral("100.68.3.98"), QStringLiteral("man_n1"), s.manualCodeDisplay);

        // Wrong manual code during HKDF -> proof rejected
        const auto wrongCodePeer = runIndependentPeerHandshake(
            s, QStringLiteral("100.68.3.98"), QStringLiteral("man_n0"), QStringLiteral("ZZZZ-ZZZZ"));
        QCOMPARE(pm.verifyPeerMutualAuth(
            s.sessionId, QStringLiteral("100.68.3.98"), wrongCodePeer.peerKp.publicKey,
            QStringLiteral("man_n0"), wrongCodePeer.peerProof).code,
            DeviceErrorCode::AuthenticationFailed);

        // Valid X25519 + manualCode proof succeeds; replaying same nonce -> ReplayDetected
        QString manSas;
        QVERIFY(pm.verifyPeerMutualAuth(
            s.sessionId, QStringLiteral("100.68.3.98"), peer.peerKp.publicKey,
            QStringLiteral("man_n1"), peer.peerProof, nullptr, &manSas).isOk());
        QCOMPARE(pm.verifyPeerMutualAuth(
            s.sessionId, QStringLiteral("100.68.3.98"), peer.peerKp.publicKey,
            QStringLiteral("man_n1"), peer.peerProof).code,
            DeviceErrorCode::ReplayDetected);

        QVERIFY(pm.confirmSasMatch(s.sessionId, manSas).isOk());
        QVERIFY(pm.confirmLocal(s.sessionId).isOk());
        QVERIFY(pm.confirmRemote(s.sessionId).isOk());
        QString pairedId;
        QVERIFY(pm.finalizePairing(s.sessionId, &pairedId).isOk());
        QCOMPARE(reg.findByDeviceId(pairedId)->trustState, TrustState::Trusted);
    }

    void trustRevocationEvidenceCleanupRollbackAndPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        PairingManager pm(&reg);

        // Pair a device via QR and attach an independent hardware_serial evidence + permission
        const PairingSession s = pm.startQrSession(QStringLiteral("Desktop"), TransportType::KdeConnect);
        const auto peer = runIndependentPeerHandshake(s, QStringLiteral("kde_1"), QStringLiteral("pn1"));
        QString qrSas;
        QVERIFY(pm.verifyPeerMutualAuth(
            s.sessionId, QStringLiteral("kde_1"), peer.peerKp.publicKey,
            QStringLiteral("pn1"), peer.peerProof, nullptr, &qrSas).isOk());
        QVERIFY(pm.confirmSasMatch(s.sessionId, qrSas).isOk());
        QVERIFY(pm.confirmLocal(s.sessionId).isOk());
        QVERIFY(pm.confirmRemote(s.sessionId).isOk());
        QString devId;
        QVERIFY(pm.finalizePairing(s.sessionId, &devId).isOk());
        QVERIFY(reg.grantPermission(devId, Capability::Notifications).isOk());

        const IdentityEvidence hwEv{
            IdentityEvidenceTier::TrustedUnique,
            QStringLiteral("hardware_serial"),
            QStringLiteral("HW_KEEP_001"),
            QStringLiteral("adb"),
            QDateTime::currentDateTimeUtc()
        };
        QVERIFY(reg.addIdentityEvidence(devId, hwEv).isOk());

        const QString oldFingerprint = reg.findByDeviceId(devId)->verifiedFingerprint;
        QVERIFY(!oldFingerprint.isEmpty());

        // Revoke trust:
        // 1) verifiedFingerprint cleared
        // 2) pairing_fingerprint removed from identityEvidences
        // 3) independent hardware_serial preserved
        // 4) permissions cleared
        QVERIFY(pm.revokeDeviceTrust(devId).isOk());
        const auto revokedRec = reg.findByDeviceId(devId);
        QVERIFY(revokedRec.has_value());
        QCOMPARE(revokedRec->trustState, TrustState::Revoked);
        QVERIFY(revokedRec->verifiedFingerprint.isEmpty());
        QVERIFY(!revokedRec->permissions.notifications);
        QCOMPARE(revokedRec->identityEvidences.size(), 1);
        QCOMPARE(revokedRec->identityEvidences.first().kind, QStringLiteral("hardware_serial"));

        // Old pairing_fingerprint MUST NOT match or auto-correlate anymore!
        const IdentityEvidence staleFpEv{
            IdentityEvidenceTier::TrustedUnique,
            QStringLiteral("pairing_fingerprint"),
            oldFingerprint,
            QStringLiteral("pairing_mutual_auth"),
            {}
        };
        QVERIFY(reg.findDeviceIdsByTrustedEvidence(staleFpEv).isEmpty());

        ConnectionManager mgr(&reg);
        DiscoveredEndpoint staleEp;
        staleEp.transport = TransportType::Tailscale;
        staleEp.transportDeviceId = QStringLiteral("100.64.0.99");
        staleEp.identityEvidences.append(staleFpEv);
        QCOMPARE(mgr.linkDiscoveredEndpoint(devId, staleEp, /*userConfirmed=*/false).code,
                 DeviceErrorCode::InvalidArgument);

        // Revoked device MUST NOT jump directly to Trusted
        QCOMPARE(reg.setTrustState(devId, TrustState::Trusted).code, DeviceErrorCode::AuthenticationFailed);

        // Revoked state persists across restart
        {
            DeviceRegistry reloaded(dir.path());
            QVERIFY(reloaded.reload().isOk());
            const auto r = reloaded.findByDeviceId(devId);
            QVERIFY(r.has_value());
            QCOMPARE(r->trustState, TrustState::Revoked);
            QVERIFY(r->verifiedFingerprint.isEmpty());
            QVERIFY(!r->permissions.notifications);
        }

        // Atomic rollback on persistence error: make registry directory read-only
        QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        const DeviceError failErr = reg.setTrustState(devId, TrustState::PendingPairing);
        QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!failErr.isOk());
        // In-memory state rolled back to Revoked!
        QCOMPARE(reg.findByDeviceId(devId)->trustState, TrustState::Revoked);
    }

    void activeMitmTwoX25519SessionsAndMandatorySasGate()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceRegistry reg(dir.path());
        PairingManager pm(&reg);

        // Alice starts manual code session
        const PairingSession s = pm.startManualCodeSession(
            QStringLiteral("Bob Phone"), TransportType::Tailscale, QStringLiteral("100.68.3.98"));

        // Mallory runs TWO separate X25519 sessions:
        //   Session AM: Alice <-> Mallory
        //   Session BM: Mallory <-> Bob
        const EphemeralKeyPair malloryKpA = PairingManager::generateX25519KeyPair();
        const EphemeralKeyPair malloryKpB = PairingManager::generateX25519KeyPair();
        const EphemeralKeyPair bobKp = PairingManager::generateX25519KeyPair();

        // Mallory computes sharedSecret_AM with Alice and sharedSecret_BM with Bob
        QByteArray sharedAM = PairingManager::computeX25519SharedSecret(malloryKpA.privateKey, s.localPublicKey);
        QByteArray sharedBM = PairingManager::computeX25519SharedSecret(bobKp.privateKey, malloryKpB.publicKey);
        QVERIFY(sharedAM != sharedBM);

        const QString nonceAM = QStringLiteral("mitm_nonce_am");
        const QString nonceBM = QStringLiteral("mitm_nonce_bm");

        // Even if Mallory learns the manual code, Alice's SAS (derived from AM) != Bob's SAS (derived from BM)
        const DerivedSessionKeys keysAM = PairingManager::deriveSessionKeys(
            sharedAM, s.sessionId, s.method, s.localPublicKey, malloryKpA.publicKey,
            s.localNonce, nonceAM, QStringLiteral("local-zethropol"), QStringLiteral("100.68.3.98"),
            s.manualCodeDisplay);
        const DerivedSessionKeys keysBM = PairingManager::deriveSessionKeys(
            sharedBM, s.sessionId, s.method, malloryKpB.publicKey, bobKp.publicKey,
            s.localNonce, nonceBM, QStringLiteral("local-zethropol"), QStringLiteral("100.68.3.98"),
            s.manualCodeDisplay);
        PairingManager::secureZero(sharedAM);
        PairingManager::secureZero(sharedBM);

        QVERIFY(keysAM.sasCode != keysBM.sasCode);

        // Mallory authenticates session AM to Alice
        const QString proofAM = PairingManager::computeChallengeProof(
            keysAM.authKey, s.sessionId, s.localNonce, nonceAM,
            QStringLiteral("100.68.3.98"), malloryKpA.publicKey);
        QString aliceSas;
        QVERIFY(pm.verifyPeerMutualAuth(
            s.sessionId, QStringLiteral("100.68.3.98"), malloryKpA.publicKey,
            nonceAM, proofAM, nullptr, &aliceSas).isOk());
        QCOMPARE(aliceSas, keysAM.sasCode);

        // User compares Alice's screen (aliceSas) with Bob's screen (keysBM.sasCode) -> MISMATCH!
        QCOMPARE(pm.confirmSasMatch(s.sessionId, keysBM.sasCode).code, DeviceErrorCode::AuthenticationFailed);

        // Even if both sides clicked confirm, finalizePairing MUST reject because SAS was NOT confirmed!
        QVERIFY(pm.confirmLocal(s.sessionId).isOk());
        QVERIFY(pm.confirmRemote(s.sessionId).isOk());
        QCOMPARE(pm.finalizePairing(s.sessionId).code, DeviceErrorCode::AuthenticationFailed);
    }
};

QTEST_MAIN(DeviceCenterPairingTest)
#include "DeviceCenterPairingTest.moc"
