package org.zethropol.agent.app.qr

import android.content.ContentResolver
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Matrix
import android.media.ExifInterface
import android.net.Uri
import java.io.InputStream

sealed class GalleryDecodeResult {
    data class Success(val payload: String) : GalleryDecodeResult()
    data class ImageUnreadable(val reason: String) : GalleryDecodeResult()
    data object QrNotFound : GalleryDecodeResult()
}

/**
 * Memory-safe, EXIF-aware QR decoder for Android Photo Picker / content:// URIs.
 * Feeds extracted pixels into the exact same QrCodeDecoder used by the camera pipeline.
 * Never logs or persists decoded QR payloads.
 */
object GalleryQrDecoder {
    private const val MAX_DECODE_DIMENSION = 2048

    fun decodeFromUri(contentResolver: ContentResolver, uri: Uri): GalleryDecodeResult {
        return decodeFromStreamProvider { contentResolver.openInputStream(uri) }
    }

    internal fun decodeFromStreamProvider(openStream: () -> InputStream?): GalleryDecodeResult {
        val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        try {
            val stream = openStream() ?: return GalleryDecodeResult.ImageUnreadable("Seçilen görsele erişilemedi.")
            stream.use { BitmapFactory.decodeStream(it, null, bounds) }
        } catch (_: Exception) {
            return GalleryDecodeResult.ImageUnreadable("Seçilen görsel okunamadı veya bozuk.")
        }

        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) {
            return GalleryDecodeResult.ImageUnreadable("Seçilen dosya geçerli bir görsel değil veya bozuk.")
        }

        val sampleSize = calculateInSampleSize(bounds.outWidth, bounds.outHeight, MAX_DECODE_DIMENSION)
        val decodeOpts = BitmapFactory.Options().apply {
            inSampleSize = sampleSize
            inPreferredConfig = Bitmap.Config.ARGB_8888
            inMutable = false
        }

        val rawBitmap: Bitmap = try {
            val stream = openStream() ?: return GalleryDecodeResult.ImageUnreadable("Seçilen görsele erişilemedi.")
            stream.use { BitmapFactory.decodeStream(it, null, decodeOpts) }
        } catch (_: OutOfMemoryError) {
            return GalleryDecodeResult.ImageUnreadable("Görsel bellek sınırını aştığı için çözümlenemedi.")
        } catch (_: Exception) {
            return GalleryDecodeResult.ImageUnreadable("Seçilen görsel çözümlenemedi.")
        } ?: return GalleryDecodeResult.ImageUnreadable("Seçilen görsel okunamadı veya bozuk.")

        val exifOrientation = try {
            openStream()?.use { ExifInterface(it).getAttributeInt(ExifInterface.TAG_ORIENTATION, ExifInterface.ORIENTATION_NORMAL) }
                ?: ExifInterface.ORIENTATION_NORMAL
        } catch (_: Exception) {
            ExifInterface.ORIENTATION_NORMAL
        }

        val orientedBitmap = applyExifOrientation(rawBitmap, exifOrientation)
        return try {
            val width = orientedBitmap.width
            val height = orientedBitmap.height
            val pixels = IntArray(width * height)
            orientedBitmap.getPixels(pixels, 0, width, 0, 0, width, height)
            val decoded = QrCodeDecoder.decodeRgbPixels(pixels, width, height)
            if (decoded != null) {
                GalleryDecodeResult.Success(decoded)
            } else {
                GalleryDecodeResult.QrNotFound
            }
        } catch (_: OutOfMemoryError) {
            GalleryDecodeResult.ImageUnreadable("Görsel bellek sınırını aştığı için işlenemedi.")
        } catch (_: Exception) {
            GalleryDecodeResult.ImageUnreadable("Görsel işlenirken beklenmeyen bir hata oluştu.")
        } finally {
            orientedBitmap.recycle()
        }
    }

    internal fun calculateInSampleSize(rawWidth: Int, rawHeight: Int, maxDimension: Int): Int {
        var sampleSize = 1
        var w = rawWidth
        var h = rawHeight
        while (w > maxDimension || h > maxDimension) {
            sampleSize *= 2
            w /= 2
            h /= 2
        }
        return sampleSize
    }

    private fun applyExifOrientation(bitmap: Bitmap, orientation: Int): Bitmap {
        val matrix = Matrix()
        when (orientation) {
            ExifInterface.ORIENTATION_ROTATE_90 -> matrix.postRotate(90f)
            ExifInterface.ORIENTATION_ROTATE_180 -> matrix.postRotate(180f)
            ExifInterface.ORIENTATION_ROTATE_270 -> matrix.postRotate(270f)
            ExifInterface.ORIENTATION_FLIP_HORIZONTAL -> matrix.preScale(-1f, 1f)
            ExifInterface.ORIENTATION_FLIP_VERTICAL -> matrix.preScale(1f, -1f)
            ExifInterface.ORIENTATION_TRANSPOSE -> {
                matrix.postRotate(90f)
                matrix.preScale(-1f, 1f)
            }
            ExifInterface.ORIENTATION_TRANSVERSE -> {
                matrix.postRotate(270f)
                matrix.preScale(-1f, 1f)
            }
            else -> return bitmap
        }
        return try {
            val transformed = Bitmap.createBitmap(bitmap, 0, 0, bitmap.width, bitmap.height, matrix, true)
            if (transformed !== bitmap) {
                bitmap.recycle()
            }
            transformed
        } catch (_: OutOfMemoryError) {
            bitmap
        }
    }
}
