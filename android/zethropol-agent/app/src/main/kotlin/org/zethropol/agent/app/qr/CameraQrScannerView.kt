package org.zethropol.agent.app.qr

import android.os.SystemClock
import android.util.Size
import androidx.camera.core.CameraSelector
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.Preview
import androidx.camera.core.resolutionselector.ResolutionSelector
import androidx.camera.core.resolutionselector.ResolutionStrategy
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.camera.view.PreviewView
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.graphics.BlendMode
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.CompositingStrategy
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.content.ContextCompat
import androidx.lifecycle.compose.LocalLifecycleOwner
import org.zethropol.agent.app.ui.theme.OrbitChromeColors
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean

/**
 * CameraX live preview + YUV ImageAnalysis QR scanner with Orbit Chrome – Neon Navy
 * Electric Cyan scan frame. Safely unbinds camera on QR capture or composable disposal.
 */
@Composable
fun CameraQrScannerView(
    modifier: Modifier = Modifier,
    onQrCaptured: (String) -> Unit,
    onScannerError: (String) -> Unit
) {
    val context = LocalContext.current
    val lifecycleOwner = LocalLifecycleOwner.current
    val analysisExecutor = remember { Executors.newSingleThreadExecutor() }
    val captured = remember { AtomicBoolean(false) }
    val lastAnalyzedAtMs = remember { java.util.concurrent.atomic.AtomicLong(0L) }
    val cameraProviderFuture = remember { ProcessCameraProvider.getInstance(context) }

    DisposableEffect(Unit) {
        onDispose {
            try {
                if (cameraProviderFuture.isDone) {
                    cameraProviderFuture.get().unbindAll()
                }
            } catch (_: Exception) {
                // Ignore cleanup exceptions
            }
            analysisExecutor.shutdown()
        }
    }

    Box(modifier = modifier) {
        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { ctx ->
                val previewView = PreviewView(ctx).apply {
                    scaleType = PreviewView.ScaleType.FILL_CENTER
                }

                cameraProviderFuture.addListener({
                    try {
                        val cameraProvider = cameraProviderFuture.get()
                        val preview = Preview.Builder().build().also {
                            it.surfaceProvider = previewView.surfaceProvider
                        }
                        val resolutionSelector = ResolutionSelector.Builder()
                            .setResolutionStrategy(
                                ResolutionStrategy(
                                    Size(1280, 720),
                                    ResolutionStrategy.FALLBACK_RULE_CLOSEST_HIGHER_THEN_LOWER
                                )
                            )
                            .build()
                        val analysis = ImageAnalysis.Builder()
                            .setResolutionSelector(resolutionSelector)
                            .setBackpressureStrategy(ImageAnalysis.STRATEGY_KEEP_ONLY_LATEST)
                            .build()

                        analysis.setAnalyzer(analysisExecutor) { imageProxy ->
                            try {
                                if (captured.get()) return@setAnalyzer
                                val nowMs = SystemClock.elapsedRealtime()
                                val prevMs = lastAnalyzedAtMs.get()
                                if (nowMs - prevMs < 120L) return@setAnalyzer
                                lastAnalyzedAtMs.set(nowMs)

                                val yPlane = imageProxy.planes.firstOrNull() ?: return@setAnalyzer
                                val buffer = yPlane.buffer.duplicate()
                                buffer.rewind()
                                val bytes = ByteArray(buffer.remaining())
                                buffer.get(bytes)

                                val decoded = QrCodeDecoder.decodeYuvPlane(
                                    yPlaneBytes = bytes,
                                    width = imageProxy.width,
                                    height = imageProxy.height,
                                    rowStride = yPlane.rowStride,
                                    pixelStride = yPlane.pixelStride,
                                    rotationDegrees = imageProxy.imageInfo.rotationDegrees
                                )
                                if (decoded != null && captured.compareAndSet(false, true)) {
                                    analysis.clearAnalyzer()
                                    ContextCompat.getMainExecutor(ctx).execute {
                                        try {
                                            cameraProvider.unbindAll()
                                        } catch (_: Exception) {
                                        }
                                        onQrCaptured(decoded)
                                    }
                                }
                            } finally {
                                imageProxy.close()
                            }
                        }

                        cameraProvider.unbindAll()
                        cameraProvider.bindToLifecycle(
                            lifecycleOwner,
                            CameraSelector.DEFAULT_BACK_CAMERA,
                            preview,
                            analysis
                        )
                    } catch (e: Exception) {
                        onScannerError("Kamera başlatılamadı: ${e.message ?: "bilinmeyen hata"}")
                    }
                }, ContextCompat.getMainExecutor(ctx))

                previewView
            }
        )

        // Orbit Chrome – Neon Navy Electric Cyan Scan Frame Overlay
        Canvas(
            modifier = Modifier
                .fillMaxSize()
                .graphicsLayer(compositingStrategy = CompositingStrategy.Offscreen)
        ) {
            val boxSize = size.minDimension * 0.68f
            val left = (size.width - boxSize) / 2f
            val top = (size.height - boxSize) / 2f
            val frameRect = Rect(left, top, left + boxSize, top + boxSize)

            // Deep navy translucent scrim
            drawRect(color = OrbitChromeColors.DeepNavyBg.copy(alpha = 0.62f))

            // Clear center cutout
            drawRoundRect(
                color = Color.Transparent,
                topLeft = frameRect.topLeft,
                size = frameRect.size,
                cornerRadius = CornerRadius(18.dp.toPx(), 18.dp.toPx()),
                blendMode = BlendMode.Clear
            )

            // Subtle chrome inner border
            drawRoundRect(
                color = OrbitChromeColors.ChromeBorder.copy(alpha = 0.55f),
                topLeft = frameRect.topLeft,
                size = frameRect.size,
                cornerRadius = CornerRadius(18.dp.toPx(), 18.dp.toPx()),
                style = Stroke(width = 1.5.dp.toPx())
            )

            // Electric Cyan corner brackets
            val strokePx = 4.dp.toPx()
            val cornerLen = 28.dp.toPx()
            val cyan = OrbitChromeColors.ElectricCyan

            // Top-left
            drawLine(cyan, Offset(left, top + cornerLen), Offset(left, top), strokePx, StrokeCap.Round)
            drawLine(cyan, Offset(left, top), Offset(left + cornerLen, top), strokePx, StrokeCap.Round)
            // Top-right
            drawLine(cyan, Offset(frameRect.right - cornerLen, top), Offset(frameRect.right, top), strokePx, StrokeCap.Round)
            drawLine(cyan, Offset(frameRect.right, top), Offset(frameRect.right, top + cornerLen), strokePx, StrokeCap.Round)
            // Bottom-left
            drawLine(cyan, Offset(left, frameRect.bottom - cornerLen), Offset(left, frameRect.bottom), strokePx, StrokeCap.Round)
            drawLine(cyan, Offset(left, frameRect.bottom), Offset(left + cornerLen, frameRect.bottom), strokePx, StrokeCap.Round)
            // Bottom-right
            drawLine(cyan, Offset(frameRect.right - cornerLen, frameRect.bottom), Offset(frameRect.right, frameRect.bottom), strokePx, StrokeCap.Round)
            drawLine(cyan, Offset(frameRect.right, frameRect.bottom), Offset(frameRect.right, frameRect.bottom - cornerLen), strokePx, StrokeCap.Round)
        }
    }
}
