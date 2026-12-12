package org.zethropol.agent.app.service

import com.google.protobuf.ByteString
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import okio.ByteString.Companion.toByteString
import org.zethropol.agent.authorization.AuthReadyAckModel
import org.zethropol.agent.authorization.AuthReadyRequestModel
import org.zethropol.agent.authorization.AuthorizationManager
import org.zethropol.agent.authorization.CapabilityRevokedModel
import org.zethropol.agent.authorization.Direction
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.events.v1.DeviceInfoEnvelope
import org.zethropol.agent.proto.events.v1.NotificationEnvelope
import org.zethropol.agent.proto.pairing.v1.AuthDirection
import org.zethropol.agent.proto.pairing.v1.AuthReadyRequest
import org.zethropol.agent.proto.pairing.v1.CapabilityRevokedNotice
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.proto.pairing.v1.SessionAuth
import org.zethropol.agent.proto.pairing.v1.SessionHello
import org.zethropol.agent.proto.pairing.v1.SessionHelloAck
import org.zethropol.agent.proto.transfer.v1.TransferEnvelope
import org.zethropol.agent.protocol.TransferProtocolValidator
import org.zethropol.agent.security.IdentityKeyStore
import org.zethropol.agent.session.DeviceSessionManager
import org.zethropol.agent.transport.OkHttpTransportFactory
import java.security.SecureRandom
import java.util.concurrent.Executors
import java.util.concurrent.ScheduledExecutorService
import java.util.concurrent.ScheduledFuture
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicInteger
import java.util.concurrent.atomic.AtomicLong
import java.util.concurrent.atomic.AtomicReference

enum class AgentConnectionState {
    DISCONNECTED,
    CONNECTING,
    AUTHENTICATING,
    CONNECTED,
    RECONNECTING,
    ERROR
}

data class AgentConnectionSnapshot(
    val state: AgentConnectionState = AgentConnectionState.DISCONNECTED,
    val desktopDeviceId: String? = null,
    val endpoint: String? = null,
    val detail: String = "Bağlı değil"
)

/**
 * Process-scoped state holder observed by MainActivity/Compose.
 * Owned and updated exclusively by AgentForegroundService / PersistentConnectionManager.
 */
object AgentConnectionStateHolder {
    private val _snapshot = MutableStateFlow(AgentConnectionSnapshot())
    val snapshot: StateFlow<AgentConnectionSnapshot> = _snapshot.asStateFlow()

    fun update(snapshot: AgentConnectionSnapshot) {
        _snapshot.value = snapshot
    }
}

/**
 * Manages persistent TLS 1.3 + P-256 WebSocket sessions to Trusted Linux Device Center peers.
 *
 * Security invariants:
 * - Only auto-connects to TrustState.TRUSTED peers.
 * - Uses pinned TLS 1.3 (OkHttpTransportFactory.buildPinnedTls13Client) with SHA-256 pin verification.
 * - Performs fresh SessionHello -> SessionHelloAck -> SessionAuth -> SessionAuthAck -> AuthReady on every connection.
 * - Never transitions to CONNECTED before AuthReadyAck(ready=true).
 * - Invalidates session & AuthorizationManager on every disconnect or network loss.
 * - Never logs secrets, nonces, or private keys.
 */
class PersistentConnectionManager(
    private val repository: PairedDesktopRepository,
    private val keyStore: IdentityKeyStore,
    private val localKeyAlias: String = "zethropol_agent_identity_p256",
    private val clientDeviceIdProvider: () -> DeviceId,
    private val endpointProvider: (DeviceId) -> String?,
    private val deviceNameProvider: () -> String = { "Android Agent" },
    private val onStateChanged: (AgentConnectionSnapshot) -> Unit = { AgentConnectionStateHolder.update(it) },
    private val scheduler: ScheduledExecutorService = Executors.newSingleThreadScheduledExecutor(),
    private val webSocketStarter: ((PairedDesktopRecord, String, WebSocketListener) -> WebSocketHandle)? = null
) {
    interface WebSocketHandle {
        fun send(bytes: ByteArray): Boolean
        fun close(code: Int, reason: String)
    }

    val authorizationManager = AuthorizationManager()
    val sessionManager = DeviceSessionManager(keyStore, localKeyAlias, authorizationManager)

    @Volatile
    var onTransferEnvelopeReceived: ((TransferEnvelope) -> Unit)? = null

    @Volatile
    var onDeviceInfoEnvelopeReceived: ((DeviceInfoEnvelope) -> Unit)? = null

    @Volatile
    var onNotificationEnvelopeReceived: ((NotificationEnvelope) -> Unit)? = null

    @Volatile
    var onCapabilityRevokedByPeer: ((Direction, Long) -> Unit)? = null

    @Volatile
    var onAuthReadyGranted: ((Direction, Long) -> Unit)? = null

    @Volatile
    var onConnectionLostCallback: (() -> Unit)? = null

    fun sendPairingEnvelopeBytes(bytes: ByteArray): Boolean {
        if (!TransferProtocolValidator.validateWireFrameSize(bytes.size)) return false
        return activeHandle.get()?.send(bytes) == true
    }

    /**
     * Returns the next positive, monotonically increasing client_msg_id for the active
     * connection session, shared across pairing, session, AuthReady, and transfer envelopes.
     * If the 32-bit counter is exhausted (Int.MAX_VALUE), triggers a clean session reset
     * so a fresh conn_session_id starts from 1 without wrap-around rejection.
     */
    fun nextClientMsgId(): Int {
        val cur = activeClientMsgId.get()
        if (cur >= Int.MAX_VALUE) {
            sessionManager.invalidateSession()
            activeHandle.getAndSet(null)?.close(1000, "client_msg_id_exhausted")
            activeClientMsgId.set(0)
            activeLastServerMsgId.set(0)
            return activeClientMsgId.incrementAndGet()
        }
        return activeClientMsgId.incrementAndGet()
    }

    private val random = SecureRandom()
    private val connectingOrConnected = AtomicBoolean(false)
    private val userDisconnected = AtomicBoolean(false)
    private val shutdownFlag = AtomicBoolean(false)
    private val reconnectAttempt = AtomicInteger(0)
    private val activeHandle = AtomicReference<WebSocketHandle?>(null)
    private val pendingReconnect = AtomicReference<ScheduledFuture<*>?>(null)
    private val activeClientMsgId = AtomicInteger(0)
    private val activeLastServerMsgId = AtomicInteger(0)
    private val activeAuthReadyRequestId = AtomicLong(0L)
    private val activeRevocationSeq = AtomicLong(0L)

    @Volatile
    var currentSnapshot: AgentConnectionSnapshot = AgentConnectionSnapshot()
        private set

    fun startOrReconnectIfTrusted() {
        if (shutdownFlag.get() || userDisconnected.get()) return
        val trusted = findFirstTrustedPeer()
        if (trusted == null) {
            publish(AgentConnectionSnapshot(AgentConnectionState.DISCONNECTED, detail = "Eşleştirilmiş güvenilir bilgisayar yok."))
            return
        }
        connectToPeer(trusted)
    }

    fun onNetworkLost() {
        if (shutdownFlag.get()) return
        onConnectionLostCallback?.invoke()
        closeActiveSocket("network_lost")
        sessionManager.invalidateSession()
        connectingOrConnected.set(false)
        if (!userDisconnected.get() && findFirstTrustedPeer() != null) {
            publish(AgentConnectionSnapshot(AgentConnectionState.RECONNECTING, detail = "Ağ kesildi; bağlantı bekleniyor..."))
        } else {
            publish(AgentConnectionSnapshot(AgentConnectionState.DISCONNECTED, detail = "Ağ bağlantısı yok."))
        }
    }

    fun onNetworkAvailable() {
        if (shutdownFlag.get() || userDisconnected.get()) return
        reconnectAttempt.set(0)
        cancelPendingReconnect()
        startOrReconnectIfTrusted()
    }

    fun disconnectByUser() {
        userDisconnected.set(true)
        onConnectionLostCallback?.invoke()
        cancelPendingReconnect()
        closeActiveSocket("user_disconnected")
        sessionManager.invalidateSession()
        connectingOrConnected.set(false)
        publish(AgentConnectionSnapshot(AgentConnectionState.DISCONNECTED, detail = "Bağlantı kullanıcı tarafından kesildi."))
    }

    fun resumeAutoReconnect() {
        userDisconnected.set(false)
        reconnectAttempt.set(0)
        startOrReconnectIfTrusted()
    }

    /**
     * Re-runs AuthReady over the active authenticated session after the user updates
     * persisted capabilityPolicy in Room. Does not grant transfer capability until
     * AuthReadyAck is verified and applied.
     */
    fun refreshCapabilitiesForActiveSession(): Boolean {
        val active = sessionManager.activeSession() ?: return false
        val latestRecord = repository.findByDeviceId(active.serverDeviceId) ?: return false
        if (latestRecord.trustState != TrustState.TRUSTED || !latestRecord.permissionsActive) {
            return false
        }
        return sendAuthReadyRequest(latestRecord, active.clientDeviceId, active.connSessionId)
    }

    /**
     * Sends a CapabilityRevokedNotice (field 32) on the active authenticated session
     * when the user disables a capability bit.
     */
    fun sendCapabilityRevokedNotice(affectedDirection: Direction, revokedCapabilities: Long): Boolean {
        if (revokedCapabilities == 0L) return false
        val active = sessionManager.activeSession() ?: return false
        val handle = activeHandle.get() ?: return false
        val protoDir = when (affectedDirection) {
            Direction.DESKTOP_TO_ANDROID -> AuthDirection.AUTH_DIRECTION_DESKTOP_TO_ANDROID
            Direction.ANDROID_TO_DESKTOP -> AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP
        }
        val notice = CapabilityRevokedNotice.newBuilder()
            .setAffectedDirection(protoDir)
            .setConnSessionId(ByteString.copyFrom(active.connSessionId))
            .setRevokerDeviceId(active.clientDeviceId.value)
            .setRevocationSeq(activeRevocationSeq.incrementAndGet())
            .setRevokedCapabilities(revokedCapabilities)
            .build()
        val env = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setClientMsgId(nextClientMsgId())
            .setCapabilityRevokedNotice(notice)
            .build()
        return handle.send(env.toByteArray())
    }

    private fun sendAuthReadyRequest(
        record: PairedDesktopRecord,
        clientId: DeviceId,
        connSessionId: ByteArray
    ): Boolean {
        val handle = activeHandle.get() ?: return false
        val reqId = activeAuthReadyRequestId.incrementAndGet()
        val requestedMask = record.capabilityPolicy.androidToDesktopMask
        val regRes = authorizationManager.registerOutgoingRequest(
            AuthReadyRequestModel(
                direction = Direction.ANDROID_TO_DESKTOP,
                connSessionId = connSessionId,
                requestId = reqId,
                senderDeviceId = clientId,
                receiverDeviceId = record.serverDeviceId,
                requestedCapabilities = requestedMask
            )
        )
        if (regRes.isFailure) return false
        val authReadyEnv = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setClientMsgId(nextClientMsgId())
            .setAuthReadyRequest(
                AuthReadyRequest.newBuilder()
                    .setDirection(AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP)
                    .setConnSessionId(ByteString.copyFrom(connSessionId))
                    .setRequestId(reqId)
                    .setSenderDeviceId(clientId.value)
                    .setReceiverDeviceId(record.serverDeviceId.value)
                    .setRequestedCapabilities(requestedMask)
                    .build()
            )
            .build()
        return handle.send(authReadyEnv.toByteArray())
    }

    fun shutdown() {
        if (!shutdownFlag.compareAndSet(false, true)) return
        onConnectionLostCallback?.invoke()
        cancelPendingReconnect()
        closeActiveSocket("service_shutdown")
        sessionManager.invalidateSession()
        connectingOrConnected.set(false)
        scheduler.shutdownNow()
        publish(AgentConnectionSnapshot(AgentConnectionState.DISCONNECTED, detail = "Servis durduruldu."))
    }

    internal fun computeBackoffWithJitterMs(attempt: Int): Long {
        val base = OkHttpTransportFactory.computeReconnectBackoffMs(attempt)
        val jitterBound = (base / 4).coerceAtLeast(100L)
        val jitter = random.nextLong(jitterBound)
        return base + jitter
    }

    private fun findFirstTrustedPeer(): Pair<PairedDesktopRecord, String>? {
        for (rec in repository.findAll()) {
            if (rec.trustState == TrustState.TRUSTED && rec.permissionsActive) {
                val ep = endpointProvider(rec.serverDeviceId)?.trim()
                if (!ep.isNullOrEmpty()) {
                    return rec to ep
                }
            }
        }
        return null
    }

    private fun connectToPeer(peer: Pair<PairedDesktopRecord, String>) {
        val (record, endpoint) = peer
        if (shutdownFlag.get() || userDisconnected.get()) return
        if (!connectingOrConnected.compareAndSet(false, true)) {
            return // Prevent parallel connection attempts
        }
        cancelPendingReconnect()
        sessionManager.invalidateSession()

        publish(
            AgentConnectionSnapshot(
                state = AgentConnectionState.CONNECTING,
                desktopDeviceId = record.serverDeviceId.value,
                endpoint = endpoint,
                detail = "Güvenli TLS 1.3 bağlantısı kuruluyor..."
            )
        )

        val clientId = clientDeviceIdProvider()
        activeClientMsgId.set(0)
        activeLastServerMsgId.set(0)
        activeAuthReadyRequestId.set(0L)
        activeRevocationSeq.set(0L)
        val clientMsgId = activeClientMsgId
        val clientConnNonceRef = AtomicReference<ByteArray?>(null)
        val serverConnNonceRef = AtomicReference<ByteArray?>(null)
        val pendingConnSessionIdRef = AtomicReference<ByteArray?>(null)

        val listener = object : WebSocketListener() {
            override fun onOpen(webSocket: WebSocket, response: Response) {
                onTransportOpened(record, endpoint, clientMsgId)
            }

            override fun onMessage(webSocket: WebSocket, bytes: okio.ByteString) {
                handleIncomingFrame(
                    rawBytes = bytes.toByteArray(),
                    record = record,
                    endpoint = endpoint,
                    clientId = clientId,
                    clientMsgId = clientMsgId,
                    serverConnNonceRef = serverConnNonceRef,
                    clientConnNonceRef = clientConnNonceRef,
                    pendingConnSessionIdRef = pendingConnSessionIdRef
                )
            }

            override fun onClosed(webSocket: WebSocket, code: Int, reason: String) {
                handleTransportClosedOrFailed(record, endpoint, "Bağlantı kapandı ($code).")
            }

            override fun onFailure(webSocket: WebSocket, t: Throwable, response: Response?) {
                handleTransportClosedOrFailed(record, endpoint, "Bağlantı hatası (${t.javaClass.simpleName}).")
            }
        }

        val handle = try {
            if (webSocketStarter != null) {
                webSocketStarter.invoke(record, endpoint, listener)
            } else {
                startRealPinnedWebSocket(record, endpoint, listener)
            }
        } catch (e: Exception) {
            connectingOrConnected.set(false)
            scheduleReconnect(record, endpoint, "Bağlantı başlatılamadı (${e.javaClass.simpleName}).")
            return
        }
        activeHandle.set(handle)
    }

    internal fun onTransportOpened(record: PairedDesktopRecord, endpoint: String, clientMsgId: AtomicInteger) {
        publish(
            AgentConnectionSnapshot(
                state = AgentConnectionState.AUTHENTICATING,
                desktopDeviceId = record.serverDeviceId.value,
                endpoint = endpoint,
                detail = "P-256 oturum kimlik doğrulaması başlatılıyor..."
            )
        )
        // Trigger server SessionHello (Stage 2.4.12 wire contract)
        val env = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setClientMsgId(clientMsgId.incrementAndGet())
            .setSessionHello(SessionHello.getDefaultInstance())
            .build()
        activeHandle.get()?.send(env.toByteArray())
    }

    internal fun handleIncomingFrame(
        rawBytes: ByteArray,
        record: PairedDesktopRecord,
        endpoint: String,
        clientId: DeviceId,
        clientMsgId: AtomicInteger,
        serverConnNonceRef: AtomicReference<ByteArray?>,
        clientConnNonceRef: AtomicReference<ByteArray?>,
        pendingConnSessionIdRef: AtomicReference<ByteArray?>
    ) {
        if (!TransferProtocolValidator.validateWireFrameSize(rawBytes.size)) {
            handleTransportClosedOrFailed(record, endpoint, "Aşırı büyük Protobuf çerçevesi.")
            return
        }
        val env = try {
            PairingEnvelope.parseFrom(rawBytes)
        } catch (_: Exception) {
            handleTransportClosedOrFailed(record, endpoint, "Geçersiz Protobuf çerçevesi.")
            return
        }
        if (env.protocolVersion != 1) {
            handleTransportClosedOrFailed(record, endpoint, "Desteklenmeyen protokol sürümü.")
            return
        }
        if (env.clientMsgId != 0 || env.serverMsgId <= 0) {
            if (sessionManager.activeSession() != null) {
                return
            }
            handleTransportClosedOrFailed(record, endpoint, "Geçersiz yön sayacı.")
            return
        }
        val prevSrvId = activeLastServerMsgId.get()
        if (env.serverMsgId <= prevSrvId) {
            if (sessionManager.activeSession() != null) {
                return
            }
            handleTransportClosedOrFailed(record, endpoint, "Eski veya yinelenen sunucu mesaj sayacı.")
            return
        }
        if (env.serverMsgId == Int.MAX_VALUE) {
            handleTransportClosedOrFailed(record, endpoint, "Sunucu mesaj sayacı sınırına ulaşıldı; oturum yenileniyor.")
            return
        }
        activeLastServerMsgId.set(env.serverMsgId)

        when (env.payloadCase) {
            PairingEnvelope.PayloadCase.SESSION_HELLO -> {
                val srvNonce = env.sessionHello.serverConnNonce.toByteArray()
                val srvId = env.sessionHello.serverDeviceId
                if (srvNonce.size != 32 || srvId != record.serverDeviceId.value) {
                    handleTransportClosedOrFailed(record, endpoint, "Geçersiz SessionHello yanıtı.")
                    return
                }
                val cliNonce = ByteArray(32).also { random.nextBytes(it) }
                serverConnNonceRef.set(srvNonce)
                clientConnNonceRef.set(cliNonce)

                // Send SessionHelloAck
                val ackEnv = PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setClientMsgId(clientMsgId.incrementAndGet())
                    .setSessionHelloAck(
                        SessionHelloAck.newBuilder()
                            .setClientDeviceId(clientId.value)
                            .setClientConnNonce(ByteString.copyFrom(cliNonce))
                            .setClientDeviceName(deviceNameProvider())
                            .build()
                    )
                    .build()
                activeHandle.get()?.send(ackEnv.toByteArray())

                // Compute conn_hash + conn_session_id and send SessionAuth
                val (connHash, connSessionId) = sessionManager.computeConnHashAndSessionId(
                    serverCertSha256Pin = record.serverCertSha256Pin,
                    serverDeviceId = record.serverDeviceId,
                    clientDeviceId = clientId,
                    serverConnNonce = srvNonce,
                    clientConnNonce = cliNonce
                )
                pendingConnSessionIdRef.set(connSessionId)
                val sigRes = sessionManager.createClientSessionAuthSignature(connHash)
                if (sigRes.isFailure) {
                    handleTransportClosedOrFailed(record, endpoint, "P-256 oturum imzası oluşturulamadı.")
                    return
                }
                val authEnv = PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setClientMsgId(clientMsgId.incrementAndGet())
                    .setSessionAuth(
                        SessionAuth.newBuilder()
                            .setConnSessionId(ByteString.copyFrom(connSessionId))
                            .setClientSignatureDer(ByteString.copyFrom(sigRes.getOrNull()!!))
                            .build()
                    )
                    .build()
                activeHandle.get()?.send(authEnv.toByteArray())
            }

            PairingEnvelope.PayloadCase.SESSION_AUTH_ACK -> {
                val srvNonce = serverConnNonceRef.get()
                val cliNonce = clientConnNonceRef.get()
                val expectedConnId = pendingConnSessionIdRef.get()
                if (srvNonce == null || cliNonce == null || expectedConnId == null) {
                    handleTransportClosedOrFailed(record, endpoint, "Sırasız SessionAuthAck alındı.")
                    return
                }
                val ack = env.sessionAuthAck
                val srvSig = ack.serverSignatureDer.toByteArray()
                val verifyRes = sessionManager.verifyServerSessionAuthAndActivate(
                    record = record,
                    clientDeviceId = clientId,
                    serverConnNonce = srvNonce,
                    clientConnNonce = cliNonce,
                    serverSignatureDer = srvSig
                )
                if (verifyRes.isFailure || !ack.connSessionId.toByteArray().contentEquals(expectedConnId)) {
                    handleTransportClosedOrFailed(record, endpoint, "Sunucu SessionAuth imzası doğrulanamadı.")
                    return
                }

                // Do NOT enter CONNECTED yet — must complete AuthReady first
                val latestRecord = repository.findByDeviceId(record.serverDeviceId) ?: record
                sendAuthReadyRequest(latestRecord, clientId, expectedConnId)
            }

            PairingEnvelope.PayloadCase.AUTH_READY_ACK -> {
                val ack = env.authReadyAck
                val active = sessionManager.activeSession()
                val responderId = runCatching { DeviceId.requireValid(ack.responderDeviceId) }.getOrNull()
                val peerId = runCatching { DeviceId.requireValid(ack.peerDeviceId) }.getOrNull()
                if (active == null
                    || !ack.ready
                    || !ack.connSessionId.toByteArray().contentEquals(active.connSessionId)
                    || responderId != record.serverDeviceId
                    || peerId != clientId
                ) {
                    handleTransportClosedOrFailed(record, endpoint, "AuthReady kimlik doğrulaması başarısız.")
                    return
                }
                val ackRes = authorizationManager.applyIncomingAck(
                    AuthReadyAckModel(
                        direction = Direction.ANDROID_TO_DESKTOP,
                        connSessionId = ack.connSessionId.toByteArray(),
                        requestId = ack.requestId,
                        requestDigest = ack.requestDigest.toByteArray(),
                        responderDeviceId = responderId,
                        peerDeviceId = peerId,
                        grantedCapabilities = ack.grantedCapabilities,
                        ready = ack.ready
                    )
                )
                if (ackRes.isFailure) {
                    handleTransportClosedOrFailed(record, endpoint, "AuthReady onayı reddedildi.")
                    return
                }
                onAuthReadyGranted?.invoke(Direction.ANDROID_TO_DESKTOP, ack.grantedCapabilities)
                reconnectAttempt.set(0)
                publish(
                    AgentConnectionSnapshot(
                        state = AgentConnectionState.CONNECTED,
                        desktopDeviceId = record.serverDeviceId.value,
                        endpoint = endpoint,
                        detail = "Güvenli oturum aktif (TLS 1.3 + P-256)."
                    )
                )
            }

            PairingEnvelope.PayloadCase.TRANSFER_ENVELOPE -> {
                if (currentSnapshot.state != AgentConnectionState.CONNECTED || sessionManager.activeSession() == null) {
                    return
                }
                onTransferEnvelopeReceived?.invoke(env.transferEnvelope)
            }

            PairingEnvelope.PayloadCase.CAPABILITY_REVOKED_NOTICE -> {
                val active = sessionManager.activeSession() ?: return
                val notice = env.capabilityRevokedNotice
                val dir = when (notice.affectedDirection) {
                    AuthDirection.AUTH_DIRECTION_DESKTOP_TO_ANDROID -> Direction.DESKTOP_TO_ANDROID
                    AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP -> Direction.ANDROID_TO_DESKTOP
                    else -> return
                }
                val revokerId = runCatching { DeviceId.requireValid(notice.revokerDeviceId) }.getOrNull() ?: return
                if (revokerId != active.serverDeviceId) return
                val revokeRes = authorizationManager.applyCapabilityRevoked(
                    CapabilityRevokedModel(
                        affectedDirection = dir,
                        connSessionId = notice.connSessionId.toByteArray(),
                        revokerDeviceId = revokerId,
                        revocationSeq = notice.revocationSeq,
                        revokedCapabilities = notice.revokedCapabilities
                    )
                )
                if (revokeRes.isSuccess) {
                    onCapabilityRevokedByPeer?.invoke(dir, notice.revokedCapabilities)
                }
            }

            PairingEnvelope.PayloadCase.DEVICE_INFO_ENVELOPE -> {
                val active = sessionManager.activeSession() ?: return
                if (currentSnapshot.state != AgentConnectionState.CONNECTED) return
                val dEnv = env.deviceInfoEnvelope
                if (dEnv.protocolVersion != 1 || !dEnv.connSessionId.toByteArray().contentEquals(active.connSessionId)) {
                    return
                }
                onDeviceInfoEnvelopeReceived?.invoke(dEnv)
            }

            PairingEnvelope.PayloadCase.NOTIFICATION_ENVELOPE -> {
                val active = sessionManager.activeSession() ?: return
                if (currentSnapshot.state != AgentConnectionState.CONNECTED) return
                val nEnv = env.notificationEnvelope
                if (nEnv.protocolVersion != 1 || !nEnv.connSessionId.toByteArray().contentEquals(active.connSessionId)) {
                    return
                }
                onNotificationEnvelopeReceived?.invoke(nEnv)
            }

            PairingEnvelope.PayloadCase.PAIR_ABORT -> {
                handleTransportClosedOrFailed(record, endpoint, "Sunucu oturumu reddetti (${env.pairAbort.errorCode.name}).")
            }

            else -> {
                handleTransportClosedOrFailed(record, endpoint, "Beklenmeyen oturum mesajı alındı.")
            }
        }
    }

    private fun handleTransportClosedOrFailed(record: PairedDesktopRecord, endpoint: String, reason: String) {
        onConnectionLostCallback?.invoke()
        closeActiveSocket("session_reset")
        sessionManager.invalidateSession()
        connectingOrConnected.set(false)
        if (shutdownFlag.get() || userDisconnected.get()) {
            return
        }
        scheduleReconnect(record, endpoint, reason)
    }

    private fun scheduleReconnect(record: PairedDesktopRecord, endpoint: String, reason: String) {
        if (shutdownFlag.get() || userDisconnected.get()) return
        val attempt = reconnectAttempt.incrementAndGet().coerceAtMost(10)
        val delayMs = computeBackoffWithJitterMs(attempt)
        publish(
            AgentConnectionSnapshot(
                state = AgentConnectionState.RECONNECTING,
                desktopDeviceId = record.serverDeviceId.value,
                endpoint = endpoint,
                detail = "$reason ${delayMs / 1000} sn sonra yeniden bağlanılacak..."
            )
        )
        cancelPendingReconnect()
        if (!scheduler.isShutdown) {
            val future = scheduler.schedule({
                startOrReconnectIfTrusted()
            }, delayMs, TimeUnit.MILLISECONDS)
            pendingReconnect.set(future)
        }
    }

    private fun cancelPendingReconnect() {
        pendingReconnect.getAndSet(null)?.cancel(false)
    }

    private fun closeActiveSocket(reason: String) {
        activeHandle.getAndSet(null)?.close(1000, reason)
    }

    private fun startRealPinnedWebSocket(
        record: PairedDesktopRecord,
        endpoint: String,
        listener: WebSocketListener
    ): WebSocketHandle {
        val wsUrl = "wss://$endpoint/"
        val client: OkHttpClient = OkHttpTransportFactory.buildPinnedTls13Client(
            expectedCertSha256Pin = record.serverCertSha256Pin,
            requireStrictExtensions = true
        )
        val ws = client.newWebSocket(Request.Builder().url(wsUrl).build(), listener)
        return object : WebSocketHandle {
            override fun send(bytes: ByteArray): Boolean = ws.send(bytes.toByteString())
            override fun close(code: Int, reason: String) {
                try {
                    ws.close(code, reason)
                } catch (_: Exception) {
                }
                client.dispatcher.executorService.shutdown()
            }
        }
    }

    private fun publish(snapshot: AgentConnectionSnapshot) {
        currentSnapshot = snapshot
        onStateChanged(snapshot)
    }
}
