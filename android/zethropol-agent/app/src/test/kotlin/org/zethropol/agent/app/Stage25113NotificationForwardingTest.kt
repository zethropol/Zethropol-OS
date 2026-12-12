package org.zethropol.agent.app

import com.google.protobuf.ByteString
import okhttp3.WebSocketListener
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.notifications.NotificationForwardingManager
import org.zethropol.agent.app.notifications.NotificationForwardingState
import org.zethropol.agent.app.notifications.NotificationPrivacyFilter
import org.zethropol.agent.app.notifications.RawAndroidNotification
import org.zethropol.agent.app.service.PersistentConnectionManager
import org.zethropol.agent.core.AgentCapabilities
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.events.v1.NotificationEventType
import org.zethropol.agent.proto.events.v1.NotificationVisibilityLevel
import org.zethropol.agent.proto.pairing.v1.AuthDirection
import org.zethropol.agent.proto.pairing.v1.AuthReadyAck
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.proto.pairing.v1.SessionAuthAck
import org.zethropol.agent.proto.pairing.v1.SessionHello
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore
import java.security.KeyPair
import java.security.KeyPairGenerator
import java.security.Signature
import java.security.spec.ECGenParameterSpec

class Stage25113NotificationForwardingTest {

    private class TestKeyStore : IdentityKeyStore {
        private val keys = mutableMapOf<String, KeyPair>()
        override fun ensureKeyPair(alias: String): AgentResult<ByteArray> {
            val kp = keys.getOrPut(alias) {
                KeyPairGenerator.getInstance("EC").apply {
                    initialize(ECGenParameterSpec("secp256r1"))
                }.generateKeyPair()
            }
            return AgentResult.Success(kp.public.encoded)
        }
        override fun getPublicKeySpkiDer(alias: String): AgentResult<ByteArray> = ensureKeyPair(alias)
        override fun signSha256Ecdsa(alias: String, rawMessage: ByteArray): AgentResult<ByteArray> {
            val kp = keys[alias] ?: return AgentResult.Failure(AgentError(AgentErrorCode.INVALID_STATE, "Missing key"))
            val sig = Signature.getInstance("SHA256withECDSA").apply {
                initSign(kp.private)
                update(rawMessage)
            }.sign()
            return AgentResult.Success(sig)
        }
        override fun deleteKeyPair(alias: String): AgentResult<Unit> {
            keys.remove(alias)
            return AgentResult.Success(Unit)
        }
    }

    @Test
    fun privacyFilterEnforcesSecretPrivateOtpSelfAndLengthLimits() {
        // 1. SECRET notification -> dropped completely
        val secret = RawAndroidNotification(
            notificationKey = "0|com.chat|1",
            packageName = "com.chat.app",
            appName = "Chat",
            title = "Secret Title",
            text = "Top secret message",
            visibility = RawAndroidNotification.VISIBILITY_SECRET
        )
        assertNull(NotificationPrivacyFilter.filterForTransmission(secret))

        // 2. OTP / 2FA Turkish & English notifications -> dropped completely
        val otpTr = RawAndroidNotification(
            notificationKey = "0|com.sms|2",
            packageName = "com.google.android.apps.messaging",
            appName = "Mesajlar",
            title = "Banka",
            text = "Tek kullanımlık doğrulama kodu: 482910",
            visibility = RawAndroidNotification.VISIBILITY_PUBLIC
        )
        assertNull(NotificationPrivacyFilter.filterForTransmission(otpTr))

        val otpAuthPkg = RawAndroidNotification(
            notificationKey = "0|com.google.android.apps.authenticator2|3",
            packageName = "com.google.android.apps.authenticator2",
            appName = "Authenticator",
            title = "Account",
            text = "123456",
            visibility = RawAndroidNotification.VISIBILITY_PUBLIC
        )
        assertNull(NotificationPrivacyFilter.filterForTransmission(otpAuthPkg))

        val bankPkg = RawAndroidNotification(
            notificationKey = "0|com.garanti.cepsubesi|4",
            packageName = "com.garanti.cepsubesi",
            appName = "Garanti BBVA",
            title = "İşlem Onayı",
            text = "Onay bekliyor",
            visibility = RawAndroidNotification.VISIBILITY_PUBLIC
        )
        assertNull(NotificationPrivacyFilter.filterForTransmission(bankPkg))

        // 3. PRIVATE notification -> title and text_preview masked, safe metadata kept
        val priv = RawAndroidNotification(
            notificationKey = "0|com.mail|5",
            packageName = "com.example.mail",
            appName = "Mail",
            title = "Private Subject",
            text = "Private body text",
            visibility = RawAndroidNotification.VISIBILITY_PRIVATE
        )
        val privRes = NotificationPrivacyFilter.filterForTransmission(priv)
        assertNotNull(privRes)
        assertEquals("", privRes!!.title)
        assertEquals("", privRes.textPreview)
        assertEquals("Mail", privRes.appName)
        assertEquals(NotificationVisibilityLevel.NOTIFICATION_VISIBILITY_PRIVATE, privRes.visibility)

        // 4. Own package -> ignored
        val selfNotif = RawAndroidNotification(
            notificationKey = "0|org.zethropol.agent.app|101",
            packageName = "org.zethropol.agent.app",
            appName = "Zethropol Agent",
            title = "Bağlı",
            text = "Oturum aktif",
            visibility = RawAndroidNotification.VISIBILITY_PUBLIC
        )
        assertNull(NotificationPrivacyFilter.filterForTransmission(selfNotif))

        // 5. PUBLIC notification -> sanitized & length clamped
        val pub = RawAndroidNotification(
            notificationKey = "0|com.example|6",
            packageName = "com.example.news",
            appName = "A".repeat(100),
            title = "Başlık\u0000\u202E" + "B".repeat(200),
            text = "İçerik\n\t" + "C".repeat(300),
            visibility = RawAndroidNotification.VISIBILITY_PUBLIC
        )
        val pubRes = NotificationPrivacyFilter.filterForTransmission(pub)
        assertNotNull(pubRes)
        assertEquals(64, pubRes!!.appName.length)
        assertTrue(pubRes.title.length in 1..128)
        assertTrue(pubRes.textPreview.length in 1..256)
        assertFalse(pubRes.title.contains('\u0000'))
        assertFalse(pubRes.title.contains('\u202E'))
        assertFalse(pubRes.textPreview.contains('\n'))
        assertFalse(pubRes.textPreview.contains('\t'))
        assertEquals(NotificationVisibilityLevel.NOTIFICATION_VISIBILITY_PUBLIC, pubRes.visibility)
    }

    @Test
    fun forwardingManagerEnforcesGatesDeduplicationUpdateRemoveAndReconnect() {
        val repo = InMemoryPairedDesktopRepository()
        val ks = TestKeyStore()
        val srvSpki = ks.ensureKeyPair("srv").getOrNull()!!
        ks.ensureKeyPair("cli")
        val serverId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val cliId = DeviceId.requireValid("33333333-3333-4333-8333-333333333333")
        val pin = ByteArray(32) { 0x44 }
        repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = serverId,
                serverPubKeySpkiDer = srvSpki,
                serverCertSha256Pin = pin,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(
                    desktopToAndroidMask = 0L,
                    androidToDesktopMask = 0L // initially OFF
                )
            )
        )

        val wireSent = mutableListOf<PairingEnvelope>()
        lateinit var listener: WebSocketListener
        val connMgr = PersistentConnectionManager(
            repository = repo,
            keyStore = ks,
            localKeyAlias = "cli",
            clientDeviceIdProvider = { cliId },
            endpointProvider = { "127.0.0.1:48921" },
            onStateChanged = {},
            webSocketStarter = { _, _, l ->
                listener = l
                object : PersistentConnectionManager.WebSocketHandle {
                    override fun send(bytes: ByteArray): Boolean {
                        wireSent.add(PairingEnvelope.parseFrom(bytes))
                        return true
                    }
                    override fun close(code: Int, reason: String) {}
                }
            }
        )

        fun authenticate(nonceSeed: Byte): ByteArray {
            val fakeWs = okhttp3.OkHttpClient().newWebSocket(
                okhttp3.Request.Builder().url("ws://127.0.0.1:1/").build(),
                object : WebSocketListener() {}
            )
            fakeWs.cancel()
            listener.onOpen(
                fakeWs,
                okhttp3.Response.Builder()
                    .request(okhttp3.Request.Builder().url("http://127.0.0.1/").build())
                    .protocol(okhttp3.Protocol.HTTP_1_1)
                    .code(101)
                    .message("Switching Protocols")
                    .build()
            )
            val srvNonce = ByteArray(32) { nonceSeed }
            listener.onMessage(
                fakeWs,
                okio.ByteString.of(
                    *PairingEnvelope.newBuilder()
                        .setProtocolVersion(1)
                        .setServerMsgId(1)
                        .setSessionHello(
                            SessionHello.newBuilder()
                                .setServerDeviceId(serverId.value)
                                .setServerConnNonce(ByteString.copyFrom(srvNonce))
                                .build()
                        ).build().toByteArray()
                )
            )
            val cliNonce = wireSent.last { it.hasSessionHelloAck() }.sessionHelloAck.clientConnNonce.toByteArray()
            val (connHash, connId) = connMgr.sessionManager.computeConnHashAndSessionId(pin, serverId, cliId, srvNonce, cliNonce)
            val srvSig = ks.signSha256Ecdsa("srv", CanonicalEncoding.buildSessionAuthServerSigInput(connHash)).getOrNull()!!
            listener.onMessage(
                fakeWs,
                okio.ByteString.of(
                    *PairingEnvelope.newBuilder()
                        .setProtocolVersion(1)
                        .setServerMsgId(2)
                        .setSessionAuthAck(
                            SessionAuthAck.newBuilder()
                                .setConnSessionId(ByteString.copyFrom(connId))
                                .setServerSignatureDer(ByteString.copyFrom(srvSig))
                                .build()
                        ).build().toByteArray()
                )
            )
            val authReq = wireSent.last { it.hasAuthReadyRequest() }.authReadyRequest
            val digest = AgentCrypto.sha256(
                CanonicalEncoding.buildAuthReadyRequestBytes(
                    connSessionId = connId,
                    direction = AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP.number,
                    requestId = authReq.requestId,
                    senderDeviceId = cliId,
                    receiverDeviceId = serverId,
                    requestedCapabilities = authReq.requestedCapabilities
                )
            )
            listener.onMessage(
                fakeWs,
                okio.ByteString.of(
                    *PairingEnvelope.newBuilder()
                        .setProtocolVersion(1)
                        .setServerMsgId(3)
                        .setAuthReadyAck(
                            AuthReadyAck.newBuilder()
                                .setDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                                .setConnSessionId(ByteString.copyFrom(connId))
                                .setRequestId(authReq.requestId)
                                .setRequestDigest(ByteString.copyFrom(digest))
                                .setResponderDeviceId(serverId.value)
                                .setPeerDeviceId(cliId.value)
                                .setGrantedCapabilities(authReq.requestedCapabilities)
                                .setReady(true)
                                .build()
                        ).build().toByteArray()
                )
            )
            return connId
        }

        connMgr.startOrReconnectIfTrusted()
        val connId1 = authenticate(0x11)

        var systemAccessEnabled = false
        val activeList = mutableListOf<RawAndroidNotification>()
        val notifEnvelopes = mutableListOf<PairingEnvelope>()
        var lastState = NotificationForwardingState()

        val mgr = NotificationForwardingManager(
            repository = repo,
            sessionManager = connMgr.sessionManager,
            isSystemListenerEnabled = { systemAccessEnabled },
            activeNotificationsProvider = { activeList.toList() },
            sendPairingEnvelopeBytes = { bytes ->
                notifEnvelopes.add(PairingEnvelope.parseFrom(bytes))
                true
            },
            clientMsgIdProvider = { connMgr.nextClientMsgId() },
            onStateChanged = { lastState = it },
            clockMs = { 1734000000000L }
        )

        val sample1 = RawAndroidNotification(
            notificationKey = "0|com.chat|10",
            packageName = "com.chat.app",
            appName = "Chat",
            title = "Ali",
            text = "Merhaba!",
            visibility = RawAndroidNotification.VISIBILITY_PUBLIC
        )
        activeList.add(sample1)

        // Both system access & Agent pref OFF -> blocked
        assertFalse(mgr.onNotificationPosted(sample1))
        assertEquals(0, notifEnvelopes.size)

        // System access ON, Agent pref still OFF -> blocked
        systemAccessEnabled = true
        assertFalse(mgr.onNotificationPosted(sample1))
        assertEquals(0, notifEnvelopes.size)

        // Enable Agent CAP_NOTIFICATIONS_BIT -> active notification synced as POSTED
        repo.updateCapabilityPolicy(
            serverId,
            CapabilityPolicy(0L, AgentCapabilities.CAP_NOTIFICATIONS_BIT)
        )
        mgr.onCapabilityUpdated()
        assertEquals(1, notifEnvelopes.size)
        val env1 = notifEnvelopes[0]
        assertTrue(env1.hasNotificationEnvelope())
        assertEquals(NotificationEventType.NOTIFICATION_EVENT_POSTED, env1.notificationEnvelope.event.eventType)
        assertEquals("0|com.chat|10", env1.notificationEnvelope.event.notificationKey)
        assertEquals("Ali", env1.notificationEnvelope.event.title)
        assertEquals("Merhaba!", env1.notificationEnvelope.event.textPreview)
        assertTrue(env1.notificationEnvelope.connSessionId.toByteArray().contentEquals(connId1))

        // Duplicate POSTED with identical content -> deduplicated
        assertFalse(mgr.onNotificationPosted(sample1))
        assertEquals(1, notifEnvelopes.size)

        // Content updated -> sent as UPDATED with same key
        val sample1Updated = sample1.copy(text = "Merhaba, müsait misin?")
        activeList[0] = sample1Updated
        assertTrue(mgr.onNotificationPosted(sample1Updated))
        assertEquals(2, notifEnvelopes.size)
        assertEquals(NotificationEventType.NOTIFICATION_EVENT_UPDATED, notifEnvelopes[1].notificationEnvelope.event.eventType)
        assertEquals("Merhaba, müsait misin?", notifEnvelopes[1].notificationEnvelope.event.textPreview)

        // Removed -> sent as REMOVED (no sensitive text)
        activeList.clear()
        assertTrue(mgr.onNotificationRemoved("0|com.chat|10", "com.chat.app"))
        assertEquals(3, notifEnvelopes.size)
        assertEquals(NotificationEventType.NOTIFICATION_EVENT_REMOVED, notifEnvelopes[2].notificationEnvelope.event.eventType)
        assertEquals("", notifEnvelopes[2].notificationEnvelope.event.title)
        assertEquals("", notifEnvelopes[2].notificationEnvelope.event.textPreview)

        // Linux remote denial -> updates Turkish status message (never leaks notification content)
        mgr.onRemotePermissionDenied()
        assertTrue(lastState.remotePermissionDenied)
        assertTrue(lastState.statusMessage.contains("Device Center"))
        assertFalse(lastState.statusMessage.contains("Merhaba"))

        // Disconnect + reconnect with new conn_session_id -> removed notification is NOT revived;
        // only currently active notification is synced with new conn_session_id
        connMgr.disconnectByUser()
        mgr.onSessionDisconnected()
        connMgr.resumeAutoReconnect()
        val connId2 = authenticate(0x22)
        assertFalse(connId1.contentEquals(connId2))
        val sample2 = RawAndroidNotification(
            notificationKey = "0|com.news|20",
            packageName = "com.news.app",
            appName = "Haber",
            title = "Güncelleme",
            text = "Yeni sürüm yayınlandı",
            visibility = RawAndroidNotification.VISIBILITY_PUBLIC
        )
        activeList.add(sample2)
        mgr.onSessionConnected()
        assertEquals(4, notifEnvelopes.size)
        assertEquals("0|com.news|20", notifEnvelopes[3].notificationEnvelope.event.notificationKey)
        assertTrue(notifEnvelopes[3].notificationEnvelope.connSessionId.toByteArray().contentEquals(connId2))
        assertFalse(lastState.remotePermissionDenied)

        // Revoking Agent preference immediately stops forwarding
        repo.updateCapabilityPolicy(serverId, CapabilityPolicy(0L, 0L))
        mgr.onCapabilityUpdated()
        val sample3 = sample2.copy(notificationKey = "0|com.news|21")
        assertFalse(mgr.onNotificationPosted(sample3))
        assertEquals(4, notifEnvelopes.size)

        connMgr.shutdown()
    }
}
