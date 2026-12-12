package org.zethropol.agent.app.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

object OrbitChromeColors {
    val DeepNavyBg = Color(0xFF071022)
    val NavySurface = Color(0xFF0D1933)
    val NavySurfaceVariant = Color(0xFF14254A)
    val ElectricCyan = Color(0xFF00E5FF)
    val ElectricCyanDim = Color(0xFF0099B8)
    val ChromeHighlight = Color(0xFFD8E4F5)
    val ChromeBorder = Color(0xFF6B84A8)
    val OnNavyText = Color(0xFFEAF2FF)
    val MutedText = Color(0xFF9EB3D1)
    val SuccessMint = Color(0xFF00E676)
    val DangerRed = Color(0xFFFF5252)
}

private val OrbitChromeDarkColorScheme = darkColorScheme(
    primary = OrbitChromeColors.ElectricCyan,
    onPrimary = OrbitChromeColors.DeepNavyBg,
    secondary = OrbitChromeColors.ChromeHighlight,
    onSecondary = OrbitChromeColors.DeepNavyBg,
    background = OrbitChromeColors.DeepNavyBg,
    onBackground = OrbitChromeColors.OnNavyText,
    surface = OrbitChromeColors.NavySurface,
    onSurface = OrbitChromeColors.OnNavyText,
    surfaceVariant = OrbitChromeColors.NavySurfaceVariant,
    onSurfaceVariant = OrbitChromeColors.MutedText,
    outline = OrbitChromeColors.ChromeBorder,
    error = OrbitChromeColors.DangerRed,
    onError = Color.White
)

@Composable
fun OrbitChromeTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = OrbitChromeDarkColorScheme,
        content = content
    )
}
