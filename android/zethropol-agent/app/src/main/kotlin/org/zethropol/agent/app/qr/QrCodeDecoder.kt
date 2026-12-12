package org.zethropol.agent.app.qr

import com.google.zxing.BarcodeFormat
import com.google.zxing.BinaryBitmap
import com.google.zxing.DecodeHintType
import com.google.zxing.LuminanceSource
import com.google.zxing.MultiFormatReader
import com.google.zxing.PlanarYUVLuminanceSource
import com.google.zxing.RGBLuminanceSource
import com.google.zxing.common.GlobalHistogramBinarizer
import com.google.zxing.common.HybridBinarizer

/**
 * Pure ZXing QR-only decoder for CameraX YUV frames and gallery RGB bitmaps.
 * Handles rowStride/pixelStride unpacking, rotation, inverted QR codes, and multi-binarizer fallbacks.
 * Never logs or persists decoded QR payloads.
 */
object QrCodeDecoder {
    private val liveHints: Map<DecodeHintType, Any> = mapOf(
        DecodeHintType.POSSIBLE_FORMATS to listOf(BarcodeFormat.QR_CODE),
        DecodeHintType.CHARACTER_SET to "UTF-8"
    )

    private val tryHarderHints: Map<DecodeHintType, Any> = mapOf(
        DecodeHintType.POSSIBLE_FORMATS to listOf(BarcodeFormat.QR_CODE),
        DecodeHintType.TRY_HARDER to true,
        DecodeHintType.CHARACTER_SET to "UTF-8"
    )

    fun decodeYuvLuminance(yPlane: ByteArray, width: Int, height: Int): String? {
        return decodeYuvPlane(
            yPlaneBytes = yPlane,
            width = width,
            height = height,
            rowStride = width,
            pixelStride = 1,
            rotationDegrees = 0
        )
    }

    fun decodeYuvPlane(
        yPlaneBytes: ByteArray,
        width: Int,
        height: Int,
        rowStride: Int,
        pixelStride: Int,
        rotationDegrees: Int
    ): String? {
        if (width <= 0 || height <= 0 || rowStride < width || pixelStride <= 0) return null
        val packed = extractPackedLuminance(yPlaneBytes, width, height, rowStride, pixelStride) ?: return null
        val normalizedRotation = ((rotationDegrees % 360) + 360) % 360
        val (upright, outW, outH) = rotateLuminance(packed, width, height, normalizedRotation)

        val source = PlanarYUVLuminanceSource(
            upright,
            outW,
            outH,
            0,
            0,
            outW,
            outH,
            false
        )
        return decodeSourceMultiStrategy(source, includeTryHarder = true)
    }

    fun decodeRgbPixels(pixels: IntArray, width: Int, height: Int): String? {
        if (width <= 0 || height <= 0 || pixels.size < width * height) return null

        // 1. Direct full-frame decode (Hybrid -> GlobalHistogram -> Inverted)
        decodeSourceMultiStrategy(RGBLuminanceSource(width, height, pixels), includeTryHarder = true)?.let { return it }

        // 2. Downscaled pass for very high-resolution images where sharp pixel grids can confuse HybridBinarizer
        if (width >= 800 && height >= 800) {
            val halfW = width / 2
            val halfH = height / 2
            val downscaled = downscaleRgb2x(pixels, width, height, halfW, halfH)
            decodeSourceMultiStrategy(RGBLuminanceSource(halfW, halfH, downscaled), includeTryHarder = true)?.let { return it }
        }

        // 3. Rotation fallback (90, 180, 270) in case an image lacks EXIF metadata
        for (deg in intArrayOf(90, 180, 270)) {
            val (rotPixels, rotW, rotH) = rotateRgbPixels(pixels, width, height, deg)
            decodeSourceMultiStrategy(RGBLuminanceSource(rotW, rotH, rotPixels), includeTryHarder = true)?.let { return it }
        }

        return null
    }

    internal fun extractPackedLuminance(
        yPlaneBytes: ByteArray,
        width: Int,
        height: Int,
        rowStride: Int,
        pixelStride: Int
    ): ByteArray? {
        if (width <= 0 || height <= 0 || rowStride < width || pixelStride <= 0) return null
        val minRequired = (height - 1) * rowStride + (width - 1) * pixelStride + 1
        if (yPlaneBytes.size < minRequired) return null

        if (rowStride == width && pixelStride == 1 && yPlaneBytes.size == width * height) {
            return yPlaneBytes
        }

        val out = ByteArray(width * height)
        var dstIdx = 0
        for (row in 0 until height) {
            val rowOffset = row * rowStride
            if (pixelStride == 1) {
                System.arraycopy(yPlaneBytes, rowOffset, out, dstIdx, width)
                dstIdx += width
            } else {
                var srcIdx = rowOffset
                for (col in 0 until width) {
                    out[dstIdx++] = yPlaneBytes[srcIdx]
                    srcIdx += pixelStride
                }
            }
        }
        return out
    }

    internal fun rotateLuminance(
        data: ByteArray,
        width: Int,
        height: Int,
        rotationDegrees: Int
    ): Triple<ByteArray, Int, Int> {
        return when (((rotationDegrees % 360) + 360) % 360) {
            90 -> {
                val out = ByteArray(width * height)
                for (y in 0 until height) {
                    val srcRow = y * width
                    val dstX = height - 1 - y
                    for (x in 0 until width) {
                        out[x * height + dstX] = data[srcRow + x]
                    }
                }
                Triple(out, height, width)
            }
            180 -> {
                val out = ByteArray(width * height)
                val last = width * height - 1
                for (i in 0 until width * height) {
                    out[last - i] = data[i]
                }
                Triple(out, width, height)
            }
            270 -> {
                val out = ByteArray(width * height)
                for (y in 0 until height) {
                    val srcRow = y * width
                    for (x in 0 until width) {
                        val dstY = width - 1 - x
                        out[dstY * height + y] = data[srcRow + x]
                    }
                }
                Triple(out, height, width)
            }
            else -> Triple(data, width, height)
        }
    }

    internal fun rotateRgbPixels(
        pixels: IntArray,
        width: Int,
        height: Int,
        rotationDegrees: Int
    ): Triple<IntArray, Int, Int> {
        return when (((rotationDegrees % 360) + 360) % 360) {
            90 -> {
                val out = IntArray(width * height)
                for (y in 0 until height) {
                    val srcRow = y * width
                    val dstX = height - 1 - y
                    for (x in 0 until width) {
                        out[x * height + dstX] = pixels[srcRow + x]
                    }
                }
                Triple(out, height, width)
            }
            180 -> {
                val out = IntArray(width * height)
                val last = width * height - 1
                for (i in 0 until width * height) {
                    out[last - i] = pixels[i]
                }
                Triple(out, width, height)
            }
            270 -> {
                val out = IntArray(width * height)
                for (y in 0 until height) {
                    val srcRow = y * width
                    for (x in 0 until width) {
                        val dstY = width - 1 - x
                        out[dstY * height + y] = pixels[srcRow + x]
                    }
                }
                Triple(out, height, width)
            }
            else -> Triple(pixels, width, height)
        }
    }

    private fun downscaleRgb2x(pixels: IntArray, width: Int, height: Int, halfW: Int, halfH: Int): IntArray {
        val out = IntArray(halfW * halfH)
        for (y in 0 until halfH) {
            val srcRow = (y * 2) * width
            val dstRow = y * halfW
            for (x in 0 until halfW) {
                out[dstRow + x] = pixels[srcRow + (x * 2)]
            }
        }
        return out
    }

    private fun decodeSourceMultiStrategy(source: LuminanceSource, includeTryHarder: Boolean): String? {
        decodeBitmap(BinaryBitmap(HybridBinarizer(source)), liveHints)?.let { return it }
        decodeBitmap(BinaryBitmap(GlobalHistogramBinarizer(source)), liveHints)?.let { return it }
        if (includeTryHarder) {
            decodeBitmap(BinaryBitmap(HybridBinarizer(source)), tryHarderHints)?.let { return it }
            val inverted = source.invert()
            decodeBitmap(BinaryBitmap(HybridBinarizer(inverted)), tryHarderHints)?.let { return it }
            decodeBitmap(BinaryBitmap(GlobalHistogramBinarizer(inverted)), tryHarderHints)?.let { return it }
        }
        return null
    }

    private fun decodeBitmap(bitmap: BinaryBitmap, hints: Map<DecodeHintType, Any>): String? {
        val reader = MultiFormatReader()
        return try {
            reader.setHints(hints)
            reader.decodeWithState(bitmap).text
        } catch (_: Exception) {
            null
        } finally {
            reader.reset()
        }
    }
}
