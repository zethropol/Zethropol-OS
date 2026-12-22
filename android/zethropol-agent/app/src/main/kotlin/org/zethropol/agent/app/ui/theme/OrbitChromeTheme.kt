package org.zethropol.agent.app.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

object OrbitChromeColors {
    // Neon Navy
    val DeepNavyBg = Color(0xFF050A18)
    val NavySurface = Color(0xFF0B132B)
    val NavySurfaceVariant = Color(0xFF111D3E)
    val SteelNavy = Color(0xFF1B2A4A)
    val BlueGraphite = Color(0xFF253653)

    // Orbit Chrome
    val OnNavyText = Color(0xFFF5F8FC)
    val ChromeHighlight = Color(0xFFDCE3EB)
    val PlatinumSilver = Color(0xFFC2CBD6)
    val PolishedTitanium = Color(0xFFAEB8C5)
    val MutedText = Color(0xFFAEB8C5)
    val SteelSilver = Color(0xFF8995A5)
    val ChromeBorder = Color(0xFF253653)
    val GraphiteMetal = Color(0xFF515D6D)

    // Neon Accents
    val ElectricCyan = Color(0xFF00E5FF)
    val ElectricBlue = Color(0xFF2979FF)
    val ElectricViolet = Color(0xFF8055D9)
    val SoftCyan = Color(0xFF72F1FF)
    val ElectricCyanDim = Color(0xFF1554C0)

    // Status
    val SuccessMint = Color(0xFF20D6A0)
    val WarningAmber = Color(0xFFFFB547)
    val DangerRed = Color(0xFFFF5268)
    val InfoBlue = Color(0xFF48A8FF)
    val DisabledGray = Color(0xFF657187)
}

private val OrbitChromeDarkColorScheme = darkColorScheme(
    primary = OrbitChromeColors.ElectricCyan,
    onPrimary = OrbitChromeColors.DeepNavyBg,
    secondary = OrbitChromeColors.ChromeHighlight,
    onSecondary = OrbitChromeColors.DeepNavyBg,
    tertiary = OrbitChromeColors.ElectricViolet,
    onTertiary = OrbitChromeColors.OnNavyText,
    background = OrbitChromeColors.NavySurface,
    onBackground = OrbitChromeColors.OnNavyText,
    surface = OrbitChromeColors.NavySurfaceVariant,
    onSurface = OrbitChromeColors.OnNavyText,
    surfaceVariant = OrbitChromeColors.SteelNavy,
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
