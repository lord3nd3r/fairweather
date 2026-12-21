package io.github.lord3nd3r.fairweather.ui.theme

import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp
import io.github.lord3nd3r.fairweather.model.ThemeMode

object FairweatherColors {
    val DarkBackground = Color(0xFF0B1220)
    val DarkSurface = Color(0xFF131D30)
    val DarkSurfaceVariant = Color(0xFF1B2840)
    val DarkOutline = Color(0xFF283A57)
    val DarkPrimary = Color(0xFF38BDF8)
    val DarkOnPrimary = Color(0xFF052033)
    val DarkPrimaryContainer = Color(0xFF0F3554)
    val DarkOnPrimaryContainer = Color(0xFFBAE6FD)
    val DarkSecondary = Color(0xFFFBBF24)
    val DarkText = Color(0xFFF1F5F9)
    val DarkMuted = Color(0xFF94A3B8)

    val LightBackground = Color(0xFFF1F6FC)
    val LightSurface = Color(0xFFFFFFFF)
    val LightSurfaceVariant = Color(0xFFE6F0FA)
    val LightOutline = Color(0xFFCBD9EA)
    val LightPrimary = Color(0xFF0284C7)
    val LightOnPrimary = Color(0xFFFFFFFF)
    val LightPrimaryContainer = Color(0xFFD6EEFF)
    val LightOnPrimaryContainer = Color(0xFF073654)
    val LightSecondary = Color(0xFFD97706)
    val LightText = Color(0xFF0F172A)
    val LightMuted = Color(0xFF475569)

    val AlertExtreme = Color(0xFFEF4444)
    val AlertSevere = Color(0xFFF97316)
    val AlertModerate = Color(0xFFEAB308)
    val AlertMinor = Color(0xFF38BDF8)
}

private val DarkColorScheme = darkColorScheme(
    primary = FairweatherColors.DarkPrimary,
    onPrimary = FairweatherColors.DarkOnPrimary,
    primaryContainer = FairweatherColors.DarkPrimaryContainer,
    onPrimaryContainer = FairweatherColors.DarkOnPrimaryContainer,
    secondary = FairweatherColors.DarkSecondary,
    onSecondary = Color(0xFF2E1E00),
    background = FairweatherColors.DarkBackground,
    onBackground = FairweatherColors.DarkText,
    surface = FairweatherColors.DarkSurface,
    onSurface = FairweatherColors.DarkText,
    surfaceVariant = FairweatherColors.DarkSurfaceVariant,
    onSurfaceVariant = FairweatherColors.DarkMuted,
    outline = FairweatherColors.DarkOutline,
    outlineVariant = Color(0xFF1E2D45),
    error = Color(0xFFF87171)
)

private val LightColorScheme = lightColorScheme(
    primary = FairweatherColors.LightPrimary,
    onPrimary = FairweatherColors.LightOnPrimary,
    primaryContainer = FairweatherColors.LightPrimaryContainer,
    onPrimaryContainer = FairweatherColors.LightOnPrimaryContainer,
    secondary = FairweatherColors.LightSecondary,
    onSecondary = Color.White,
    background = FairweatherColors.LightBackground,
    onBackground = FairweatherColors.LightText,
    surface = FairweatherColors.LightSurface,
    onSurface = FairweatherColors.LightText,
    surfaceVariant = FairweatherColors.LightSurfaceVariant,
    onSurfaceVariant = FairweatherColors.LightMuted,
    outline = FairweatherColors.LightOutline,
    outlineVariant = Color(0xFFDCE6F2),
    error = Color(0xFFDC2626)
)

private val FairweatherTypography = Typography(
    displayLarge = TextStyle(
        fontSize = 64.sp,
        fontWeight = FontWeight.Light,
        letterSpacing = (-2.0).sp
    ),
    headlineMedium = TextStyle(
        fontSize = 24.sp,
        fontWeight = FontWeight.SemiBold,
        letterSpacing = (-0.4).sp
    ),
    titleLarge = TextStyle(
        fontSize = 19.sp,
        fontWeight = FontWeight.SemiBold
    ),
    titleMedium = TextStyle(
        fontSize = 15.sp,
        fontWeight = FontWeight.SemiBold
    ),
    bodyMedium = TextStyle(
        fontSize = 14.sp,
        lineHeight = 20.sp
    ),
    labelMedium = TextStyle(
        fontSize = 12.sp,
        fontWeight = FontWeight.Medium,
        letterSpacing = 0.2.sp
    ),
    labelSmall = TextStyle(
        fontSize = 11.sp,
        fontWeight = FontWeight.Medium
    )
)

@Composable
fun FairweatherTheme(
    themeMode: ThemeMode,
    content: @Composable () -> Unit
) {
    val isDark = when (themeMode) {
        ThemeMode.DARK -> true
        ThemeMode.LIGHT -> false
        ThemeMode.SYSTEM -> isSystemInDarkTheme()
    }
    MaterialTheme(
        colorScheme = if (isDark) DarkColorScheme else LightColorScheme,
        typography = FairweatherTypography,
        content = content
    )
}
