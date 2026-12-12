package org.zethropol.agent.app

import com.google.protobuf.ByteString
import okhttp3.WebSocketListener
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.service.AgentConnectionState
import org.zethropol.agent.app.service.PersistentConnectionManager
import org.zethropol.agent.app.transfer.AndroidTransferEngine
import org.zethropol.agent.app.transfer.AndroidTransferState
import org.zethropol.agent.app.transfer.CommitResult
import org.zethropol.agent.app.transfer.CommitStrategy
import org.zethropol.agent.app.transfer.SourceFileHandle
import org.zethropol.agent.app.transfer.SourceFileInfo
import org.zethropol.agent.app.transfer.TransferErrorFormatter
import org.zethropol.agent.app.transfer.TransferResumeMetadata
import org.zethropol.agent.app.transfer.TransferStorageProvider
import org.zethropol.agent.core.AgentError
import org.zethropol.agent.core.AgentErrorCode
import org.zethropol.agent.core.AgentResult
import org.zethropol.agent.core.DeviceId
import org.zethropol.agent.persistence.CapabilityPolicy
import org.zethropol.agent.persistence.InMemoryPairedDesktopRepository
import org.zethropol.agent.persistence.PairedDesktopRecord
import org.zethropol.agent.persistence.TrustState
import org.zethropol.agent.proto.pairing.v1.AuthDirection
import org.zethropol.agent.proto.pairing.v1.AuthReadyAck
import org.zethropol.agent.proto.pairing.v1.PairingEnvelope
import org.zethropol.agent.proto.pairing.v1.SessionAuthAck
import org.zethropol.agent.proto.pairing.v1.SessionHello
import org.zethropol.agent.proto.transfer.v1.TransferChunk
import org.zethropol.agent.proto.transfer.v1.TransferDirection
import org.zethropol.agent.proto.transfer.v1.TransferEnvelope
import org.zethropol.agent.proto.transfer.v1.TransferOffer
import org.zethropol.agent.proto.transfer.v1.TransferRejectReason
import org.zethropol.agent.protocol.CanonicalEncoding
import org.zethropol.agent.security.AgentCrypto
import org.zethropol.agent.security.IdentityKeyStore
import java.io.ByteArrayInputStream
import java.io.File
import java.io.InputStream
import java.nio.file.Files
import java.security.KeyPair
import java.security.KeyPairGenerator
import java.security.MessageDigest
import java.security.Signature
import java.security.spec.ECGenParameterSpec

class Stage25104ReceiverDecidesProtocolTest {

    private class TestKeyStore : IdentityKeyStore {
        private val keys = HashMap<String, KeyPair>()
        override fun ensureKeyPair(alias: String): AgentResult<ByteArray> {
            val kp = keys.getOrPut(alias) {
                KeyPairGenerator.getInstance("EC").apply { initialize(ECGenParameterSpec("secp256r1")) }.generateKeyPair()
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

    private class DiskStorage(private val rootDir: File) : TransferStorageProvider {
        var deletedCount = 0
        override fun openSource(uri: String): SourceFileHandle = object : SourceFileHandle {
            val data = "hello".toByteArray()
            override val info = SourceFileInfo(uri, "hello.txt", data.size.toLong(), "text/plain")
            override fun openInputStream(): InputStream = ByteArrayInputStream(data)
            override fun close() {}
        }
        override fun checkAvailableStorageBytes(): Long = 1024L * 1024L * 100L
        override fun getStagingFile(transferIdHex: String): File = File(rootDir, "$transferIdHex.part")
        override fun saveResumeMetadata(metadata: TransferResumeMetadata): Boolean = true
        override fun loadResumeMetadata(transferIdHex: String): TransferResumeMetadata? = null
        override fun deleteStagingAndMetadata(transferIdHex: String) {
            deletedCount++
            File(rootDir, "$transferIdHex.part").delete()
        }
        override fun destinationExists(targetUri: String): Boolean = false
        override fun commitStagingToDestination(stagingFile: File, targetUri: String, expectedSha256: ByteArray): CommitResult =
            CommitResult.Success(CommitStrategy.VERIFIED_SAF_COPY, expectedSha256)
    }

    @Test
    fun `revoking Android receive permission mid-transfer immediately stops transfer, cleans staging, and notifies Linux`() {
        val repo = InMemoryPairedDesktopRepository()
        val ks = TestKeyStore()
        val srvSpki = ks.ensureKeyPair("srv").getOrNull()!!
        ks.ensureKeyPair("cli")
        val srvId = DeviceId.requireValid("11111111-1111-4111-8111-111111111111")
        val cliId = DeviceId.requireValid("22222222-2222-4222-8222-222222222222")
        val pin = ByteArray(32) { 0x33 }
        repo.upsert(
            PairedDesktopRecord(
                serverDeviceId = srvId,
                serverPubKeySpkiDer = srvSpki,
                serverCertSha256Pin = pin,
                trustState = TrustState.TRUSTED,
                permissionsActive = true,
                capabilityPolicy = CapabilityPolicy(
                    desktopToAndroidMask = AndroidTransferEngine.CAP_FILE_TRANSFER_BIT,
                    androidToDesktopMask = 0L
                )
            )
        )
        val sent = mutableListOf<PairingEnvelope>()
        lateinit var listener: WebSocketListener
        val mgr = PersistentConnectionManager(
            repository = repo,
            keyStore = ks,
            localKeyAlias = "cli",
            clientDeviceIdProvider = { cliId },
            endpointProvider = { "127.0.0.1:4433" },
            onStateChanged = {},
            webSocketStarter = { _, _, l ->
                listener = l
                object : PersistentConnectionManager.WebSocketHandle {
                    override fun send(bytes: ByteArray): Boolean {
                        sent.add(PairingEnvelope.parseFrom(bytes))
                        return true
                    }
                    override fun close(code: Int, reason: String) {}
                }
            }
        )
        mgr.startOrReconnectIfTrusted()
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
        val srvNonce = ByteArray(32) { 0x44 }
        listener.onMessage(
            fakeWs,
            okio.ByteString.of(
                *PairingEnvelope.newBuilder()
                    .setProtocolVersion(1)
                    .setServerMsgId(1)
                    .setSessionHello(
                        SessionHello.newBuilder()
                            .setServerDeviceId(srvId.value)
                            .setServerConnNonce(ByteString.copyFrom(srvNonce))
                            .build()
                    ).build().toByteArray()
            )
        )
        val cliNonce = sent.last { it.hasSessionHelloAck() }.sessionHelloAck.clientConnNonce.toByteArray()
        val (connHash, connId) = mgr.sessionManager.computeConnHashAndSessionId(pin, srvId, cliId, srvNonce, cliNonce)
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
        val authReq = sent.last { it.hasAuthReadyRequest() }.authReadyRequest
        val digest = AgentCrypto.sha256(
            CanonicalEncoding.buildAuthReadyRequestBytes(
                connSessionId = connId,
                direction = AuthDirection.AUTH_DIRECTION_ANDROID_TO_DESKTOP.number,
                requestId = authReq.requestId,
                senderDeviceId = cliId,
                receiverDeviceId = srvId,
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
                            .setResponderDeviceId(srvId.value)
                            .setPeerDeviceId(cliId.value)
                            .setGrantedCapabilities(0L)
                            .setReady(true)
                            .build()
                    ).build().toByteArray()
            )
        )
        assertEquals(AgentConnectionState.CONNECTED, mgr.currentSnapshot.state)

        val tmpDir = Files.createTempDirectory("zeth_t25104").toFile()
        val storage = DiskStorage(tmpDir)
        val engine = AndroidTransferEngine(
            repository = repo,
            sessionManager = mgr.sessionManager,
            authorizationManager = mgr.authorizationManager,
            storageProvider = storage,
            sendPairingEnvelopeBytes = { mgr.sendPairingEnvelopeBytes(it) },
            clientMsgIdProvider = { mgr.nextClientMsgId() }
        )

        val payload = ByteArray(131_072) { 0x3A }
        val sha = MessageDigest.getInstance("SHA-256").digest(payload)
        val tid = ByteArray(16) { 0x66 }
        val tidHex = tid.joinToString("") { "%02x".format(it) }

        // Start incoming Linux -> Android transfer and write chunk 0
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(1L)
                .setTransferOffer(
                    TransferOffer.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setConnSessionId(ByteString.copyFrom(connId))
                        .setDirection(TransferDirection.TRANSFER_DIRECTION_DESKTOP_TO_ANDROID)
                        .setFileName("mid_revoke.bin")
                        .setTotalBytes(payload.size.toLong())
                        .setChunkSize(65536)
                        .setExpectedSha256(ByteString.copyFrom(sha))
                        .build()
                ).build()
        )
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(2L)
                .setTransferChunk(
                    TransferChunk.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setChunkIndex(0L)
                        .setOffset(0L)
                        .setData(ByteString.copyFrom(payload, 0, 65536))
                        .build()
                ).build()
        )
        assertEquals(AndroidTransferState.IN_PROGRESS, engine.currentSnapshot.state)
        assertTrue(storage.getStagingFile(tidHex).exists())

        // Revoke Android receive permission mid-transfer
        assertTrue(repo.updateCapabilityPolicy(srvId, CapabilityPolicy(0L, 0L)))
        assertTrue(engine.syncIncomingPermissionFromRepository())

        assertEquals(AndroidTransferState.FAILED, engine.currentSnapshot.state)
        assertEquals("android_incoming_permission_revoked", engine.currentSnapshot.errorDetail)
        assertFalse(storage.getStagingFile(tidHex).exists())
        assertTrue(storage.deletedCount >= 1)

        val reject = sent.last { it.hasTransferEnvelope() && it.transferEnvelope.hasTransferReject() }.transferEnvelope.transferReject
        assertEquals(TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED, reject.reason)

        // Late chunk 1 after revoke MUST NOT write staging file or reactivate transfer
        engine.handleIncomingTransferEnvelope(
            TransferEnvelope.newBuilder()
                .setProtocolVersion(1)
                .setConnSessionId(ByteString.copyFrom(connId))
                .setTransferId(ByteString.copyFrom(tid))
                .setMsgSeq(3L)
                .setTransferChunk(
                    TransferChunk.newBuilder()
                        .setTransferId(ByteString.copyFrom(tid))
                        .setChunkIndex(1L)
                        .setOffset(65536L)
                        .setData(ByteString.copyFrom(payload, 65536, 65536))
                        .build()
                ).build()
        )
        assertFalse(storage.getStagingFile(tidHex).exists())
        assertEquals(AndroidTransferState.FAILED, engine.currentSnapshot.state)

        // Verify clear Turkish UI error formatting for Linux permission denial
        val formattedLinuxDeny = TransferErrorFormatter.format(TransferRejectReason.TRANSFER_REJECT_PERMISSION_DENIED.name)
        assertEquals(
            "Bilgisayarda (Device Center) dosya aktarımı izni kapalı olduğu için aktarım reddedildi.",
            formattedLinuxDeny?.userMessage
        )

        engine.shutdown()
        mgr.shutdown()
    }
}
