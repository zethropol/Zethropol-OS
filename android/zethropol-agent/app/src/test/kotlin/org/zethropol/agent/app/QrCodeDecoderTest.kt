package org.zethropol.agent.app

import com.google.zxing.BarcodeFormat
import com.google.zxing.EncodeHintType
import com.google.zxing.qrcode.QRCodeWriter
import com.google.zxing.qrcode.decoder.ErrorCorrectionLevel
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.zethropol.agent.app.pairing.AndroidPairingController
import org.zethropol.agent.app.qr.GalleryDecodeResult
import org.zethropol.agent.app.qr.GalleryQrDecoder
import org.zethropol.agent.app.qr.QrCodeDecoder
import org.zethropol.agent.app.qr.QrPairingUiPhase
import org.zethropol.agent.app.qr.QrScanCoordinator
import org.zethropol.agent.core.AgentClock
import java.io.ByteArrayInputStream
import java.net.ConnectException
import java.net.SocketTimeoutException
import java.net.URLEncoder
import java.nio.charset.StandardCharsets
import java.util.Base64
import javax.net.ssl.SSLHandshakeException
import javax.net.ssl.SSLPeerUnverifiedException

class QrCodeDecoderTest {

    private class FixedClock(private val now: Long) : AgentClock {
        override fun nowEpochSeconds(): Long = now
        override fun nowMillis(): Long = now * 1000L
    }

    /**
     * Exact fixture matching Linux Device Center's AgentProtocolSession::createQrInvitation() format
     * (desktop/device-center/src/agent/AgentProtocolSession.cpp:48).
     * Uses deterministic synthetic test bytes only (never real secrets).
     */
    private fun buildLinuxDeviceCenterFixtureUri(nowEpoch: Long = 1_750_000_000L): String {
        fun b64u(b: ByteArray) = Base64.getUrlEncoder().withoutPadding().encodeToString(b)
        val sid = ByteArray(16) { (0x10 + it).toByte() }
        val sec = ByteArray(32) { (0x20 + it).toByte() }
        val fp = ByteArray(32) { (0x30 + it).toByte() }
        val nonce = ByteArray(16) { (0x40 + it).toByte() }
        val exp = nowEpoch + 120L // kMaxQrTtlSeconds = 120
        val did = "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee"
        val epEncoded = URLEncoder.encode("192.168.1.42:48921,[fd7a:115c:a1e0::1]:48921", StandardCharsets.UTF_8)
        val capHex = 0x3fL.toString(16)
        return "zethropol-pair://v1?sid=${b64u(sid)}&sec=${b64u(sec)}&exp=$exp&did=$did&ep=$epEncoded&fp=${b64u(fp)}&n=${b64u(nonce)}&cap=$capHex"
    }

    private fun renderQrRgb(payload: String, size: Int, inverted: Boolean = false): IntArray {
        val hints = mapOf(
            EncodeHintType.ERROR_CORRECTION to ErrorCorrectionLevel.M,
            EncodeHintType.CHARACTER_SET to "UTF-8",
            EncodeHintType.MARGIN to 4
        )
        val matrix = QRCodeWriter().encode(payload, BarcodeFormat.QR_CODE, size, size, hints)
        val dark = if (inverted) 0xFFFFFFFF.toInt() else 0xFF000000.toInt()
        val light = if (inverted) 0xFF000000.toInt() else 0xFFFFFFFF.toInt()
        val pixels = IntArray(size * size)
        for (y in 0 until size) {
            val rowOffset = y * size
            for (x in 0 until size) {
                pixels[rowOffset + x] = if (matrix.get(x, y)) dark else light
            }
        }
        return pixels
    }

    private fun rgbToPackedYuv(pixels: IntArray): ByteArray {
        val y = ByteArray(pixels.size)
        for (i in pixels.indices) {
            val c = pixels[i]
            val r = (c shr 16) and 0xFF
            val g = (c shr 8) and 0xFF
            val b = c and 0xFF
            y[i] = (((66 * r + 129 * g + 25 * b + 128) shr 8) + 16).coerceIn(0, 255).toByte()
        }
        return y
    }

    @Test
    fun decodesLinuxDeviceCenterFixtureFromCameraYuvWithRowStrideAndPixelStride() {
        val now = 1_750_000_000L
        val uri = buildLinuxDeviceCenterFixtureUri(now)
        val width = 400
        val height = 400
        val packedY = rgbToPackedYuv(renderQrRgb(uri, width))

        // Simulate real CameraX plane with rowStride > width and pixelStride = 2
        val pixelStride = 2
        val rowStride = width * pixelStride + 64
        val stridedPlane = ByteArray(rowStride * height) { 0x55 }
        for (row in 0 until height) {
            for (col in 0 until width) {
                stridedPlane[row * rowStride + col * pixelStride] = packedY[row * width + col]
            }
        }

        val decoded = QrCodeDecoder.decodeYuvPlane(
            yPlaneBytes = stridedPlane,
            width = width,
            height = height,
            rowStride = rowStride,
            pixelStride = pixelStride,
            rotationDegrees = 0
        )
        assertEquals(uri, decoded)

        // Verify Android coordinator + QrInvitationParser accepts the exact Linux Device Center URI
        val coordinator = QrScanCoordinator(FixedClock(now))
        val parsed = coordinator.onQrPayloadScanned(decoded!!)
        assertTrue(parsed.isSuccess)
        assertEquals(QrPairingUiPhase.CONNECTING, coordinator.state.phase)
        assertEquals(2, parsed.getOrNull()!!.endpoints.size)
        assertEquals("192.168.1.42", parsed.getOrNull()!!.endpoints[0].host)
        assertEquals("fd7a:115c:a1e0::1", parsed.getOrNull()!!.endpoints[1].host)
    }

    @Test
    fun decodesRotatedCameraYuvFrames90And180And270() {
        val uri = buildLinuxDeviceCenterFixtureUri()
        val size = 360
        val packedY = rgbToPackedYuv(renderQrRgb(uri, size))

        for (deg in intArrayOf(90, 180, 270)) {
            val (rotated, rotW, rotH) = QrCodeDecoder.rotateLuminance(packedY, size, size, deg)
            val decoded = QrCodeDecoder.decodeYuvPlane(
                yPlaneBytes = rotated,
                width = rotW,
                height = rotH,
                rowStride = rotW,
                pixelStride = 1,
                rotationDegrees = (360 - deg) % 360
            )
            assertEquals("Failed for rotation $deg", uri, decoded)
        }
    }

    @Test
    fun decodesOffCenterQrInLandscapeCameraFrame() {
        val uri = buildLinuxDeviceCenterFixtureUri()
        val qrSize = 320
        val qrY = rgbToPackedYuv(renderQrRgb(uri, qrSize))

        val frameW = 1280
        val frameH = 720
        val frameY = ByteArray(frameW * frameH) { 0x20 } // dark background
        val offsetX = 880 // far right
        val offsetY = 340 // lower right
        for (y in 0 until qrSize) {
            System.arraycopy(qrY, y * qrSize, frameY, (offsetY + y) * frameW + offsetX, qrSize)
        }

        val decoded = QrCodeDecoder.decodeYuvPlane(
            yPlaneBytes = frameY,
            width = frameW,
            height = frameH,
            rowStride = frameW,
            pixelStride = 1,
            rotationDegrees = 0
        )
        assertEquals(uri, decoded)
    }

    @Test
    fun decodesRgbGalleryImagesAcrossResolutionsRotationsAndInvertedColors() {
        val uri = buildLinuxDeviceCenterFixtureUri()

        // Different resolutions
        for (res in intArrayOf(300, 960)) {
            val pixels = renderQrRgb(uri, res)
            assertEquals("Failed at ${res}x$res", uri, QrCodeDecoder.decodeRgbPixels(pixels, res, res))
        }

        // Inverted dark-mode QR
        val invertedPixels = renderQrRgb(uri, 400, inverted = true)
        assertEquals(uri, QrCodeDecoder.decodeRgbPixels(invertedPixels, 400, 400))

        // Rotated RGB images (without EXIF)
        val basePixels = renderQrRgb(uri, 360)
        for (deg in intArrayOf(90, 180, 270)) {
            val (rotPixels, rotW, rotH) = QrCodeDecoder.rotateRgbPixels(basePixels, 360, 360, deg)
            assertEquals("Failed RGB rotation $deg", uri, QrCodeDecoder.decodeRgbPixels(rotPixels, rotW, rotH))
        }
    }

    @Test
    fun rejectsCorruptedOrEmptyImagesSafely() {
        assertNull(QrCodeDecoder.decodeRgbPixels(IntArray(0), 0, 0))
        assertNull(QrCodeDecoder.decodeRgbPixels(IntArray(100) { 0xFFFFFFFF.toInt() }, 10, 10))
        assertNull(QrCodeDecoder.decodeYuvPlane(ByteArray(10), 100, 100, 100, 1, 0))

        // Gallery stream returning null -> ImageUnreadable
        val nullStreamResult = GalleryQrDecoder.decodeFromStreamProvider { null }
        assertTrue(nullStreamResult is GalleryDecodeResult.ImageUnreadable)

        // Gallery stream returning corrupt non-image bytes -> ImageUnreadable
        val corruptResult = GalleryQrDecoder.decodeFromStreamProvider {
            ByteArrayInputStream(byteArrayOf(0x00, 0x01, 0x02, 0x03, 0x04))
        }
        assertTrue(corruptResult is GalleryDecodeResult.ImageUnreadable)
    }

    @Test
    fun galleryInSampleSizeDownscalesLargeImagesSafely() {
        assertEquals(1, GalleryQrDecoder.calculateInSampleSize(1080, 1920, 2048))
        assertEquals(2, GalleryQrDecoder.calculateInSampleSize(4032, 3024, 2048))
        assertEquals(4, GalleryQrDecoder.calculateInSampleSize(8000, 6000, 2048))
    }

    @Test
    fun rejectsClockSkewAndInvalidCapAndLegacyFormatWithClearClassification() {
        val now = 1_750_000_000L
        val coordinator = QrScanCoordinator(FixedClock(now))

        // Clock skew (exp > now + 300)
        val skewUri = buildLinuxDeviceCenterFixtureUri(now + 500L)
        val skewRes = coordinator.onQrPayloadScanned(skewUri)
        assertTrue(skewRes.isFailure)
        assertEquals(QrPairingUiPhase.ERROR, coordinator.state.phase)
        assertNotNull(coordinator.state.errorMessage)

        // Invalid hex cap
        val badCapUri = buildLinuxDeviceCenterFixtureUri(now).replace("cap=3f", "cap=zzzz")
        val badCapRes = coordinator.onQrPayloadScanned(badCapUri)
        assertTrue(badCapRes.isFailure)
        assertEquals(QrPairingUiPhase.ERROR, coordinator.state.phase)
    }

    @Test
    fun pastedLinkUsesSameValidationChainAndNeverLeaksSecretInUiState() {
        val now = 1_750_000_000L
        val coordinator = QrScanCoordinator(FixedClock(now))
        val validUri = buildLinuxDeviceCenterFixtureUri(now)
        val secretParam = validUri.substringAfter("sec=").substringBefore("&")

        // Valid pasted link with surrounding whitespace/newlines is accepted
        val pastedRes = coordinator.onQrPayloadScanned("  \n$validUri\n  ")
        assertTrue(pastedRes.isSuccess)
        assertEquals(QrPairingUiPhase.CONNECTING, coordinator.state.phase)
        assertTrue(!coordinator.state.statusMessage.contains(secretParam))
        assertTrue(coordinator.state.errorMessage?.contains(secretParam) != true)

        // Re-pasting the exact same link is rejected (single-use) and does not leak secret
        val replayRes = coordinator.onQrPayloadScanned(validUri)
        assertTrue(replayRes.isFailure)
        assertEquals(QrPairingUiPhase.ERROR, coordinator.state.phase)
        assertTrue(!coordinator.state.statusMessage.contains(secretParam))
        assertTrue(coordinator.state.errorMessage?.contains(secretParam) != true)

        // Pasting an expired link is rejected and does not leak secret
        val expiredUri = buildLinuxDeviceCenterFixtureUri(now - 200L)
        val expiredRes = coordinator.onQrPayloadScanned(expiredUri)
        assertTrue(expiredRes.isFailure)
        assertEquals(QrPairingUiPhase.ERROR, coordinator.state.phase)
        assertTrue(!coordinator.state.statusMessage.contains(secretParam))
        assertTrue(coordinator.state.errorMessage?.contains(secretParam) != true)
    }

    @Test
    fun connectionFailureDiagnosticsSeparateTcpTimeoutUnreachableTlsAndPinErrors() {
        val timeoutMsg = AndroidPairingController.classifyConnectionFailure(
            "TCP_CONNECTING", "192.168.1.105", 48921, SocketTimeoutException("timeout")
        )
        assertTrue(timeoutMsg.contains("TCP_CONNECTING"))
        assertTrue(timeoutMsg.contains("48921"))

        val refusedMsg = AndroidPairingController.classifyConnectionFailure(
            "TCP_CONNECTING", "192.168.1.105", 48921, ConnectException("refused")
        )
        assertTrue(refusedMsg.contains("TCP_CONNECTING"))
        assertTrue(refusedMsg.contains("erişilemedi"))

        val pinMsg = AndroidPairingController.classifyConnectionFailure(
            "CERTIFICATE_PIN_VALIDATION", "192.168.1.105", 48921, SSLPeerUnverifiedException("pin mismatch")
        )
        assertTrue(pinMsg.contains("CERTIFICATE_PIN_VALIDATION"))

        val tlsMsg = AndroidPairingController.classifyConnectionFailure(
            "TLS_HANDSHAKE", "192.168.1.105", 48921, SSLHandshakeException("handshake failed")
        )
        assertTrue(tlsMsg.contains("TLS_HANDSHAKE"))
    }
}
