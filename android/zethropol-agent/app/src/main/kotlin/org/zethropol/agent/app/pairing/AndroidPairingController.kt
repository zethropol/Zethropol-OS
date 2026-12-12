package org.zethropol.agent.app.pairing

import com.google.protobuf.ByteString
import okhttp3.Call
import okhttp3.EventListener
import okhttp3.Handshake
import okhttp3.OkHttpClient
import okhttp3.Protocol
import okhttp3.Request
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import okio.ByteString.Companion.toByteString
import java.io.IOException
import java.net.ConnectException
import java.net.InetSocketAddress
import java.net.Proxy
import java.net.SocketTimeoutException
import java.security.cert.CertificateException
import javax.net.ssl.SSLHandshakeException
import javax.net.ssl.SSLPeerUnverifiedException
import org.zethropol.agent.core.AgentClock
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.pairing.PairingStage
import org.zethropol.agent.pairing.PairingStateMachine
import org.zethropol.agent.pairing.QrInvitation
import org.zethropol.agent.persistence.PairedDesktopRepository
import org.zethropol.agent.proto.pairing.v1.PairAuth
import org.zethropol.agent.proto.pairing.v1.PairCompleteAck
import org.zethropol.agent.proto.pairing.v1.PairFinalizedAck
import org.zethropol.agent.proto.pairing.v1.PairHello
import org.zethropol.agent.proto.pairing.v1.PairProof
import org.zethropol.agent.proto.pairing.v1.PairUserConfirmation
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore
import org.zethropol.agent.transport.OkHttpTransportFactory
import java.security.SecureRandom
import java.util.UUID

interface PairingEventListener {
    fun onSasReady(sasCode: String)
    fun onPendingTrust()
    fun onTrusted()
    fun onError(message: String)
}

/**
 * Connects a validated QrInvitation over pinned TLS 1.3 WebSocket to Linux Device Center
 * and drives PairingStateMachine without bypassing any Stage 1.5 security check.
 *
 * Security invariants:
 * - Always pins serverCertSha256Pin via OkHttpTransportFactory.buildPinnedTls13Client.
 * - Never logs raw QR URI or qrSecret.
 * - Never persists TRUSTED state before PairingStateMachine.onPairFinalized succeeds.
 */
class AndroidPairingController(
    private val keyStore: IdentityKeyStore,
    private val repository: PairedDesktopRepository,
    private val clock: AgentClock,
    private val localKeyAlias: String = "zethropol_agent_identity_p256",
    private val clientDeviceIdProvider: () -> DeviceId = {
        DeviceId.parse(UUID.randomUUID().toString().lowercase()).getOrNull()!!
    },
    private val deviceNameProvider: () -> String = { "Android Agent" }
) {
    private var activeClient: OkHttpClient? = null
    private var activeSocket: WebSocket? = null
    private var stateMachine: PairingStateMachine? = null
    private var activeInvitation: QrInvitation? = null
    private var clientDeviceId: DeviceId? = null
    private var pendingAuthAckMsgId: Int? = null
    private var pendingServerSigDer: ByteArray? = null
    private var lastTranscriptHash: ByteArray? = null
    private var lastSasTag: ByteArray? = null

    fun startPairing(invitation: QrInvitation, listener: PairingEventListener) {
        cancel()

        val pubKeyRes = keyStore.ensureKeyPair(localKeyAlias)
        if (pubKeyRes.isFailure) {
            invitation.wipeSecret()
            listener.onError("Android Keystore kimlik anahtarı hazırlanamadı: ${pubKeyRes.errorOrNull()?.message}")
            return
        }
        val clientPubKeySpki = pubKeyRes.getOrNull()!!
        val clientId = clientDeviceIdProvider()
        val clientNonce = ByteArray(32).also { SecureRandom().nextBytes(it) }

        val sm = PairingStateMachine(
            invitation = invitation,
            clientDeviceId = clientId,
            clientPubKeySpki = clientPubKeySpki,
            clientNonce = clientNonce,
            keyStore = keyStore,
            localKeyAlias = localKeyAlias,
            repository = repository,
            clock = clock
        )
        activeInvitation = invitation
        clientDeviceId = clientId
        stateMachine = sm

        val endpoint = invitation.endpoints.first()
        val hostPart = if (endpoint.host.contains(':')) "[${endpoint.host}]" else endpoint.host
        val wsUrl = "wss://$hostPart:${endpoint.port}/"

        val connectionStage = java.util.concurrent.atomic.AtomicReference("TCP_CONNECTING")
        val stageListener = object : EventListener() {
            override fun connectStart(call: Call, inetSocketAddress: InetSocketAddress, proxy: Proxy) {
                connectionStage.set("TCP_CONNECTING")
            }

            override fun secureConnectStart(call: Call) {
                connectionStage.set("TLS_HANDSHAKE")
            }

            override fun secureConnectEnd(call: Call, handshake: Handshake?) {
                connectionStage.set("CERTIFICATE_PIN_VALIDATION")
            }

            override fun connectEnd(call: Call, inetSocketAddress: InetSocketAddress, proxy: Proxy, protocol: Protocol?) {
                connectionStage.set("TCP_CONNECTED")
            }
        }

        val client = OkHttpTransportFactory.buildPinnedTls13Client(
            expectedCertSha256Pin = invitation.serverCertSha256Pin,
            requireStrictExtensions = true,
            eventListener = stageListener
        )
        activeClient = client

        val request = Request.Builder().url(wsUrl).build()
        activeSocket = client.newWebSocket(request, object : WebSocketListener() {
            override fun onOpen(webSocket: WebSocket, response: Response) {
                connectionStage.set("WEBSOCKET_CONNECTED")
                val msgIdRes = sm.beginHello()
                if (msgIdRes.isFailure) {
                    failAndClose(sm, listener, msgIdRes.errorOrNull()?.message ?: "PairHello başlatılamadı.")
                    return
                }
                connectionStage.set("PAIRING_PROTOCOL_STARTED")
                val env = PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setSessionId(ByteString.copyFrom(invitation.sessionId))
                    .setClientMsgId(msgIdRes.getOrNull()!!)
                    .setPairHello(
                        PairHello.newBuilder()
                            .setClientDeviceId(clientId.value)
                            .setClientNonce(ByteString.copyFrom(clientNonce))
                            .setClientPubKeySpki(ByteString.copyFrom(clientPubKeySpki))
                            .setCapabilities(invitation.supportedCapabilities)
                            .setClientDeviceName(deviceNameProvider())
                            .build()
                    )
                    .build()
                webSocket.send(env.toByteArray().toByteString())
            }

            override fun onMessage(webSocket: WebSocket, bytes: okio.ByteString) {
                handleIncomingFrame(webSocket, bytes.toByteArray(), sm, invitation, clientId, listener)
            }

            override fun onFailure(webSocket: WebSocket, t: Throwable, response: Response?) {
                if (sm.stage != PairingStage.TRUSTED && sm.stage != PairingStage.ABORTED) {
                    val diagnostic = classifyConnectionFailure(connectionStage.get(), endpoint.host, endpoint.port, t)
                    sm.abort(AgentErrorCode.INVALID_STATE, diagnostic)
                    listener.onError(diagnostic)
                }
            }
        })
    }

    fun submitUserSasDecision(approved: Boolean, listener: PairingEventListener) {
        val sm = stateMachine ?: return
        val inv = activeInvitation ?: return
        val cid = clientDeviceId ?: return
        val ws = activeSocket ?: return

        val res = sm.submitLocalUserConfirmation(approved)
        if (res.isFailure) {
            ws.close(1000, "user_rejected")
            listener.onError(if (!approved) "SAS kodu kullanıcı tarafından reddedildi." else (res.errorOrNull()?.message ?: "SAS onayı başarısız."))
            return
        }

        val t2 = lastTranscriptHash
        val tag = lastSasTag
        if (t2 == null || tag == null) {
            failAndClose(sm, listener, "SAS doğrulama durumu eksik.")
            return
        }

        val env = PairingEnvelope.newBuilder()
            .setProtocolVersion(1)
            .setSessionId(ByteString.copyFrom(inv.sessionId))
            .setClientMsgId(4)
            .setPairUserConfirmation(
                PairUserConfirmation.newBuilder()
                    .setApproverDeviceId(cid.value)
                    .setPeerDeviceId(inv.serverDeviceId.value)
                    .setTranscriptHash(ByteString.copyFrom(t2))
                    .setSasConfirmationTag(ByteString.copyFrom(tag))
                    .setApproved(true)
                    .build()
            )
            .build()
        ws.send(env.toByteArray().toByteString())
    }

    fun cancel() {
        try {
            stateMachine?.abort(AgentErrorCode.INVALID_STATE, "Kullanıcı iptal etti.")
        } catch (_: Exception) {
        }
        try {
            activeSocket?.close(1000, "cancelled")
        } catch (_: Exception) {
        }
        activeSocket = null
        activeClient?.dispatcher?.executorService?.shutdown()
        activeClient = null
        stateMachine = null
        activeInvitation?.wipeSecret()
        activeInvitation = null
        pendingAuthAckMsgId = null
        pendingServerSigDer = null
        lastTranscriptHash = null
        lastSasTag = null
    }

    private fun handleIncomingFrame(
        ws: WebSocket,
        rawBytes: ByteArray,
        sm: PairingStateMachine,
        invitation: QrInvitation,
        clientId: DeviceId,
        listener: PairingEventListener
    ) {
        val env = try {
            PairingEnvelope.parseFrom(rawBytes)
        } catch (_: Exception) {
            failAndClose(sm, listener, "Geçersiz Protobuf zarfı alındı.")
            return
        }

        if (env.protocolVersion != 1) {
            failAndClose(sm, listener, "Desteklenmeyen protokol sürümü.")
            return
        }

        when (env.payloadCase) {
            PairingEnvelope.PayloadCase.PAIR_HELLO_ACK -> {
                val ack = env.pairHelloAck
                val srvId = DeviceId.parse(ack.serverDeviceId).getOrNull()
                if (srvId == null) {
                    failAndClose(sm, listener, "Geçersiz sunucu cihaz kimliği.")
                    return
                }
                val proofRes = sm.onPairHelloAck(
                    serverMsgId = env.serverMsgId,
                    serverDeviceId = srvId,
                    srvNonce = ack.serverNonce.toByteArray(),
                    srvPubKeySpki = ack.serverPubKeySpki.toByteArray()
                )
                if (proofRes.isFailure) {
                    failAndClose(sm, listener, proofRes.errorOrNull()?.message ?: "PairHelloAck reddedildi.")
                    return
                }
                val out = PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setSessionId(ByteString.copyFrom(invitation.sessionId))
                    .setClientMsgId(2)
                    .setPairProof(
                        PairProof.newBuilder()
                            .setClientQrHmac(ByteString.copyFrom(proofRes.getOrNull()!!))
                            .build()
                    )
                    .build()
                ws.send(out.toByteArray().toByteString())
            }

            PairingEnvelope.PayloadCase.PAIR_PROOF_ACK -> {
                val sigRes = sm.onPairProofAck(
                    serverMsgId = env.serverMsgId,
                    serverQrHmac = env.pairProofAck.serverQrHmac.toByteArray()
                )
                if (sigRes.isFailure) {
                    failAndClose(sm, listener, sigRes.errorOrNull()?.message ?: "PairProofAck doğrulaması başarısız.")
                    return
                }
                val out = PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setSessionId(ByteString.copyFrom(invitation.sessionId))
                    .setClientMsgId(3)
                    .setPairAuth(
                        PairAuth.newBuilder()
                            .setClientSignatureDer(ByteString.copyFrom(sigRes.getOrNull()!!))
                            .build()
                    )
                    .build()
                ws.send(out.toByteArray().toByteString())
            }

            PairingEnvelope.PayloadCase.PAIR_AUTH_ACK -> {
                pendingAuthAckMsgId = env.serverMsgId
                pendingServerSigDer = env.pairAuthAck.serverSignatureDer.toByteArray()
            }

            PairingEnvelope.PayloadCase.PAIR_SAS -> {
                val authAckId = pendingAuthAckMsgId
                val srvSig = pendingServerSigDer
                if (authAckId == null || srvSig == null) {
                    failAndClose(sm, listener, "PairAuthAck olmadan PairSas alındı.")
                    return
                }
                val sasTag = env.pairSas.sasConfirmationTag.toByteArray()
                val sasRes = sm.onPairAuthAckAndSas(
                    authAckMsgId = authAckId,
                    serverSignatureDer = srvSig,
                    sasMsgId = env.serverMsgId,
                    receivedSasTag = sasTag
                )
                if (sasRes.isFailure) {
                    failAndClose(sm, listener, sasRes.errorOrNull()?.message ?: "SAS doğrulaması başarısız.")
                    return
                }
                lastSasTag = sasTag
                lastTranscriptHash = sm.currentTranscriptHash()
                listener.onSasReady(sasRes.getOrNull()!!)
            }

            PairingEnvelope.PayloadCase.PAIR_USER_CONFIRMATION -> {
                val conf = env.pairUserConfirmation
                val approver = DeviceId.parse(conf.approverDeviceId).getOrNull()
                val peer = DeviceId.parse(conf.peerDeviceId).getOrNull()
                if (approver == null || peer == null) {
                    failAndClose(sm, listener, "Geçersiz uzaktan onay kimliği.")
                    return
                }
                val tHash = conf.transcriptHash.toByteArray()
                lastTranscriptHash = tHash
                val res = sm.onRemoteUserConfirmation(
                    serverMsgId = env.serverMsgId,
                    approverDeviceId = approver,
                    peerDeviceId = peer,
                    transcriptHash = tHash,
                    receivedSasTag = conf.sasConfirmationTag.toByteArray(),
                    approved = conf.approved
                )
                if (res.isFailure) {
                    failAndClose(sm, listener, res.errorOrNull()?.message ?: "Bilgisayar SAS onayı reddedildi.")
                }
            }

            PairingEnvelope.PayloadCase.PAIR_COMPLETE -> {
                val complete = env.pairComplete
                val res = sm.onPairComplete(env.serverMsgId, complete.transcriptHash.toByteArray())
                if (res.isFailure) {
                    failAndClose(sm, listener, res.errorOrNull()?.message ?: "PairComplete reddedildi.")
                    return
                }
                listener.onPendingTrust()
                val out = PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setSessionId(ByteString.copyFrom(invitation.sessionId))
                    .setClientMsgId(5)
                    .setPairCompleteAck(
                        PairCompleteAck.newBuilder()
                            .setTranscriptHash(ByteString.copyFrom(res.getOrNull()!!))
                            .setAck(true)
                            .build()
                    )
                    .build()
                ws.send(out.toByteArray().toByteString())
            }

            PairingEnvelope.PayloadCase.PAIR_FINALIZED -> {
                val fin = env.pairFinalized
                val res = sm.onPairFinalized(
                    serverMsgId = env.serverMsgId,
                    transcriptHash = fin.transcriptHash.toByteArray(),
                    trustEstablished = fin.trustEstablished
                )
                if (res.isFailure) {
                    failAndClose(sm, listener, res.errorOrNull()?.message ?: "PairFinalized reddedildi.")
                    return
                }
                val out = PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setSessionId(ByteString.copyFrom(invitation.sessionId))
                    .setClientMsgId(6)
                    .setPairFinalizedAck(
                        PairFinalizedAck.newBuilder()
                            .setTranscriptHash(ByteString.copyFrom(res.getOrNull()!!))
                            .setAck(true)
                            .build()
                    )
                    .build()
                ws.send(out.toByteArray().toByteString())
                listener.onTrusted()
            }

            PairingEnvelope.PayloadCase.PAIR_ABORT -> {
                failAndClose(sm, listener, "Sunucu eşleştirmeyi sonlandırdı: ${env.pairAbort.errorCode.name}")
            }

            else -> {
                failAndClose(sm, listener, "Beklenmeyen eşleştirme mesajı alındı.")
            }
        }
    }

    private fun failAndClose(sm: PairingStateMachine, listener: PairingEventListener, reason: String) {
        sm.abort(AgentErrorCode.INVALID_STATE, reason)
        activeSocket?.close(1000, "abort")
        listener.onError(reason)
    }

    companion object {
        /**
         * Classifies transport failures by stage without ever including secrets or full QR URIs.
         */
        internal fun classifyConnectionFailure(
            stage: String,
            host: String,
            port: Int,
            error: Throwable
        ): String {
            return when {
                error is SocketTimeoutException ->
                    "[$stage] TCP bağlantı zaman aşımı ($host:$port). Linux güvenlik duvarının $port/TCP portuna izin verdiğini ve iki cihazın aynı ağda olduğunu kontrol edin."
                error is ConnectException ->
                    "[$stage] Sunucuya erişilemedi ($host:$port). Device Center uygulamasının açık ve $port/TCP portunu dinliyor olduğunu kontrol edin."
                error is SSLPeerUnverifiedException || error is CertificateException || error.cause is CertificateException ->
                    "[CERTIFICATE_PIN_VALIDATION] TLS 1.3 SHA-256 sertifika pin doğrulaması başarısız."
                error is SSLHandshakeException ->
                    "[TLS_HANDSHAKE] TLS 1.3 el sıkışması başarısız (${error.javaClass.simpleName})."
                error is IOException ->
                    "[$stage] Ağ/WebSocket bağlantı hatası (${error.javaClass.simpleName})."
                else ->
                    "[$stage] Bağlantı hatası (${error.javaClass.simpleName})."
            }
        }
    }
}
