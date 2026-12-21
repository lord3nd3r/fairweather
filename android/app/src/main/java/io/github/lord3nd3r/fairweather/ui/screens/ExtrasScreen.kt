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
import io.github.lord3nd3r.fairweather.model.*
import io.github.lord3nd3r.fairweather.ui.WeatherUiState
import io.github.lord3nd3r.fairweather.ui.components.MoonPhaseGraphic
import io.github.lord3nd3r.fairweather.util.WeatherUtils
import java.util.Locale
import kotlin.math.roundToInt

@Composable
fun ExtrasScreen(
    state: WeatherUiState,
    modifier: Modifier = Modifier
) {
    val aqi = state.snapshot.airQuality
    val marine = state.snapshot.marine
    val settings = state.settings
    val moon = WeatherUtils.calculateMoonInfo()
    val today = state.snapshot.daily.firstOrNull()

    LazyColumn(
        modifier = modifier.fillMaxSize(),
        contentPadding = PaddingValues(16.dp),
        verticalArrangement = Arrangement.spacedBy(14.dp)
    ) {
        // Air Quality Card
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
                        Icon(Icons.Rounded.Air, contentDescription = null, tint = MaterialTheme.colorScheme.primary)
                        Text("Air Quality", style = MaterialTheme.typography.titleLarge)
                    }
                    if (aqi.valid) {
                        val aqiColor = aqiBadgeColor(aqi.usAqi)
                        Surface(
                            shape = RoundedCornerShape(12.dp),
                            color = aqiColor.copy(alpha = 0.16f),
                            border = BorderStroke(1.dp, aqiColor.copy(alpha = 0.45f))
                        ) {
                            Text(
                                text = "US AQI ${aqi.usAqi.roundToInt()} • ${WeatherUtils.usAqiCategory(aqi.usAqi)}",
                                style = MaterialTheme.typography.labelMedium,
                                color = aqiColor,
                                fontWeight = FontWeight.SemiBold,
                                modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp)
                            )
                        }
                    }
                }

                Spacer(Modifier.height(14.dp))

                if (!aqi.valid) {
                    Text(
                        text = "Loading Open-Meteo air quality metrics…",
                        style = MaterialTheme.typography.bodyMedium,
                        color = MaterialTheme.colorScheme.onSurfaceVariant
                    )
                } else {
                    LinearProgressIndicator(
                        progress = { (aqi.usAqi / 300.0).coerceIn(0.02, 1.0).toFloat() },
                        color = aqiBadgeColor(aqi.usAqi),
                        trackColor = MaterialTheme.colorScheme.surfaceVariant,
                        modifier = Modifier
                            .fillMaxWidth()
                            .height(8.dp)
                    )
                    Spacer(Modifier.height(14.dp))
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        PollutantStat("PM2.5", String.format(Locale.US, "%.1f µg/m³", aqi.pm25))
                        PollutantStat("PM10", String.format(Locale.US, "%.1f µg/m³", aqi.pm10))
                        PollutantStat("Ozone (O₃)", String.format(Locale.US, "%.0f µg/m³", aqi.ozone))
                    }
                    Spacer(Modifier.height(12.dp))
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        PollutantStat("NO₂", String.format(Locale.US, "%.1f µg/m³", aqi.nitrogenDioxide))
                        PollutantStat("EU AQI", "${aqi.europeanAqi.roundToInt()}")
                        PollutantStat("UV Index", String.format(Locale.US, "%.1f", aqi.uvIndex))
                    }
                }
            }
        }

        // Marine / Coastal Card
        item {
            SectionCard {
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Icon(Icons.Rounded.Waves, contentDescription = null, tint = MaterialTheme.colorScheme.primary)
                    Text("Marine & Coastal", style = MaterialTheme.typography.titleLarge)
                }
                Spacer(Modifier.height(12.dp))

                if (!marine.valid) {
                    Text(
                        text = "Checking marine conditions…",
                        style = MaterialTheme.typography.bodyMedium,
                        color = MaterialTheme.colorScheme.onSurfaceVariant
                    )
                } else if (!marine.available) {
                    Text(
                        text = "No marine wave telemetry at ${state.activeLocation.shortName()}. Marine forecasts are available for coastal and offshore locations.",
                        style = MaterialTheme.typography.bodyMedium,
                        color = MaterialTheme.colorScheme.onSurfaceVariant
                    )
                } else {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        PollutantStat(
                            "Wave Height",
                            WeatherUtils.formatWaveHeight(marine.waveHeightM, settings.tempUnit)
                        )
                        PollutantStat(
                            "Direction",
                            "${WeatherUtils.compassDirection(marine.waveDirectionDeg)} (${marine.waveDirectionDeg}°)"
                        )
                        PollutantStat(
                            "Period",
                            String.format(Locale.US, "%.1f s", marine.wavePeriodSec)
                        )
                    }
                    if (marine.swellHeightM > 0.0) {
                        Spacer(Modifier.height(12.dp))
                        HorizontalDivider(color = MaterialTheme.colorScheme.outline.copy(alpha = 0.25f))
                        Spacer(Modifier.height(12.dp))
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.SpaceBetween
                        ) {
                            PollutantStat(
                                "Primary Swell",
                                WeatherUtils.formatWaveHeight(marine.swellHeightM, settings.tempUnit)
                            )
                            PollutantStat(
                                "Swell Dir",
                                WeatherUtils.compassDirection(marine.swellDirectionDeg)
                            )
                            PollutantStat(
                                "Swell Period",
                                String.format(Locale.US, "%.1f s", marine.swellPeriodSec)
                            )
                        }
                    }
                }
            }
        }

        // Sun & Moon Quick Summary
        item {
            SectionCard {
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Icon(Icons.Rounded.NightsStay, contentDescription = null, tint = MaterialTheme.colorScheme.secondary)
                    Text("Sun & Moon", style = MaterialTheme.typography.titleLarge)
                }
                Spacer(Modifier.height(12.dp))
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(16.dp)
                ) {
                    MoonPhaseGraphic(phaseFraction = moon.phaseFraction, size = 64.dp)
                    Column(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(3.dp)) {
                        Text(moon.phaseName, style = MaterialTheme.typography.titleMedium)
                        Text(
                            text = "Illumination: ${moon.illuminationPercent.roundToInt()}%  •  Age: ${String.format(Locale.US, "%.1f", moon.ageDays)} days",
                            style = MaterialTheme.typography.bodyMedium,
                            color = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                        if (today != null) {
                            val dl = WeatherUtils.calculateDaylightInfo(
                                today.sunriseIso, today.sunsetIso, state.snapshot.current.observedAtIso
                            )
                            if (dl != null) {
                                Text(
                                    text = "Sunrise ${dl.sunriseLabel}  •  Sunset ${dl.sunsetLabel}",
                                    style = MaterialTheme.typography.labelMedium,
                                    color = MaterialTheme.colorScheme.primary
                                )
                            }
                        }
                    }
                }
            }
        }

        item { Spacer(Modifier.height(16.dp)) }
    }
}

@Composable
private fun PollutantStat(label: String, value: String) {
    Column {
        Text(
            text = label,
            style = MaterialTheme.typography.labelSmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant
        )
        Spacer(Modifier.height(2.dp))
        Text(
            text = value,
            style = MaterialTheme.typography.titleMedium
        )
    }
}

private fun aqiBadgeColor(aqi: Double): Color = when {
    aqi <= 50.0 -> Color(0xFF22C55E)
    aqi <= 100.0 -> Color(0xFFEAB308)
    aqi <= 150.0 -> Color(0xFFF97316)
    aqi <= 200.0 -> Color(0xFFEF4444)
    aqi <= 300.0 -> Color(0xFFA855F7)
    else -> Color(0xFFBE123C)
}
