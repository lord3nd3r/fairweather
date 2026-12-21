package io.github.lord3nd3r.fairweather.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.*
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import io.github.lord3nd3r.fairweather.ui.WeatherUiState
import io.github.lord3nd3r.fairweather.ui.components.KpBarChart
import io.github.lord3nd3r.fairweather.ui.components.MoonPhaseGraphic
import io.github.lord3nd3r.fairweather.util.WeatherUtils
import java.util.Locale
import kotlin.math.roundToInt

@Composable
fun SpaceScreen(
    state: WeatherUiState,
    onOpenSettings: () -> Unit,
    modifier: Modifier = Modifier
) {
    val space = state.spaceWeather
    val mars = state.marsWeather
    val moon = WeatherUtils.calculateMoonInfo()

    LazyColumn(
        modifier = modifier.fillMaxSize(),
        contentPadding = PaddingValues(16.dp),
        verticalArrangement = Arrangement.spacedBy(14.dp)
    ) {
        // NOAA SWPC Planetary Kp Index
        item {
            SectionCard {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Icon(Icons.Rounded.AutoAwesome, contentDescription = null, tint = MaterialTheme.colorScheme.primary)
                        Text("Geomagnetic Kp Index", style = MaterialTheme.typography.titleLarge)
                    }
                    if (space.valid) {
                        val kpColor = kpColor(space.kpIndex)
                        Surface(
                            shape = RoundedCornerShape(12.dp),
                            color = kpColor.copy(alpha = 0.16f),
                            border = BorderStroke(1.dp, kpColor.copy(alpha = 0.45f))
                        ) {
                            Text(
                                text = "Kp ${String.format(Locale.US, "%.1f", space.kpIndex)}",
                                style = MaterialTheme.typography.titleMedium,
                                color = kpColor,
                                fontWeight = FontWeight.Bold,
                                modifier = Modifier.padding(horizontal = 10.dp, vertical = 4.dp)
                            )
                        }
                    }
                }

                Spacer(Modifier.height(10.dp))

                if (!space.valid) {
                    Text(
                        text = "Loading NOAA Space Weather Prediction Center Kp index…",
                        style = MaterialTheme.typography.bodyMedium,
                        color = MaterialTheme.colorScheme.onSurfaceVariant
                    )
                } else {
                    Text(
                        text = space.geomagneticScale,
                        style = MaterialTheme.typography.titleMedium,
                        color = kpColor(space.kpIndex)
                    )
                    if (space.observedAt.isNotBlank()) {
                        Text(
                            text = "Observed: ${space.observedAt} UTC",
                            style = MaterialTheme.typography.labelMedium,
                            color = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                    }
                    Spacer(Modifier.height(14.dp))
                    KpBarChart(history = space.history)
                }
            }
        }

        // Moon Phase Card
        item {
            SectionCard {
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Icon(Icons.Rounded.Brightness2, contentDescription = null, tint = MaterialTheme.colorScheme.secondary)
                    Text("Lunar Phase", style = MaterialTheme.typography.titleLarge)
                }
                Spacer(Modifier.height(14.dp))
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(18.dp)
                ) {
                    MoonPhaseGraphic(phaseFraction = moon.phaseFraction, size = 84.dp)
                    Column(
                        modifier = Modifier.weight(1f),
                        verticalArrangement = Arrangement.spacedBy(4.dp)
                    ) {
                        Text(moon.phaseName, style = MaterialTheme.typography.titleLarge)
                        Text(
                            text = "Illumination: ${moon.illuminationPercent.roundToInt()}%",
                            style = MaterialTheme.typography.bodyMedium
                        )
                        Text(
                            text = "Lunar Age: ${String.format(Locale.US, "%.1f", moon.ageDays)} days",
                            style = MaterialTheme.typography.bodyMedium,
                            color = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                        Text(
                            text = "Full Moon in ${moon.daysToFullMoon}d  •  New Moon in ${moon.daysToNewMoon}d",
                            style = MaterialTheme.typography.labelMedium,
                            color = MaterialTheme.colorScheme.primary
                        )
                    }
                }
            }
        }

        // Mars Weather (NASA InSight)
        item {
            SectionCard {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Icon(Icons.Rounded.Public, contentDescription = null, tint = Color(0xFFFB923C))
                        Text("Mars Weather (InSight)", style = MaterialTheme.typography.titleLarge)
                    }
                }
                Spacer(Modifier.height(10.dp))

                if (mars.valid && mars.sols.isNotEmpty()) {
                    mars.sols.take(4).forEachIndexed { idx, sol ->
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .padding(vertical = 6.dp),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Column {
                                Text("Sol ${sol.sol}", style = MaterialTheme.typography.titleMedium)
                                Text(
                                    text = sol.season.replaceFirstChar { it.uppercase() },
                                    style = MaterialTheme.typography.labelSmall,
                                    color = MaterialTheme.colorScheme.onSurfaceVariant
                                )
                            }
                            Column(horizontalAlignment = Alignment.End) {
                                val tStr = if (sol.maxTempC != null && sol.minTempC != null) {
                                    "H: ${WeatherUtils.formatTemp(sol.maxTempC, state.settings.tempUnit, false)}  L: ${WeatherUtils.formatTemp(sol.minTempC, state.settings.tempUnit, false)}"
                                } else "Temp N/A"
                                Text(tStr, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Medium)
                                val pStr = sol.pressurePa?.let { String.format(Locale.US, "%.0f Pa", it) } ?: "Pressure N/A"
                                Text(
                                    text = pStr,
                                    style = MaterialTheme.typography.labelSmall,
                                    color = MaterialTheme.colorScheme.onSurfaceVariant
                                )
                            }
                        }
                        if (idx < mars.sols.take(4).lastIndex) {
                            HorizontalDivider(color = MaterialTheme.colorScheme.outline.copy(alpha = 0.25f))
                        }
                    }
                } else {
                    Text(
                        text = mars.statusMessage.ifBlank {
                            "NASA InSight sol telemetry is currently unavailable or rate-limited."
                        },
                        style = MaterialTheme.typography.bodyMedium,
                        color = MaterialTheme.colorScheme.onSurfaceVariant
                    )
                    if (state.settings.nasaApiKey.isBlank()) {
                        Spacer(Modifier.height(10.dp))
                        OutlinedButton(onClick = onOpenSettings) {
                            Icon(Icons.Rounded.Key, contentDescription = null, modifier = Modifier.size(16.dp))
                            Spacer(Modifier.width(8.dp))
                            Text("Add Optional NASA API Key")
                        }
                    }
                }
            }
        }

        item { Spacer(Modifier.height(16.dp)) }
    }
}

private fun kpColor(kp: Double): Color = when {
    kp >= 7.0 -> Color(0xFFEF4444)
    kp >= 5.0 -> Color(0xFFF97316)
    kp >= 4.0 -> Color(0xFFFACC15)
    else -> Color(0xFF22C55E)
}
