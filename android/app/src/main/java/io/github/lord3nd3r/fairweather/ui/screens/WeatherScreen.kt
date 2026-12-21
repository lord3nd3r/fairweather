package io.github.lord3nd3r.fairweather.ui.screens

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.*
import androidx.compose.material3.*
import androidx.compose.material3.pulltorefresh.PullToRefreshBox
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import io.github.lord3nd3r.fairweather.model.*
import io.github.lord3nd3r.fairweather.ui.WeatherUiState
import io.github.lord3nd3r.fairweather.ui.components.DaylightArcView
import io.github.lord3nd3r.fairweather.ui.components.HourlyTempPrecipChart
import io.github.lord3nd3r.fairweather.ui.components.WeatherIcon
import io.github.lord3nd3r.fairweather.ui.theme.FairweatherColors
import io.github.lord3nd3r.fairweather.util.WeatherUtils
import kotlin.math.roundToInt

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun WeatherScreen(
    state: WeatherUiState,
    onRefresh: () -> Unit,
    onNextSnark: () -> Unit,
    modifier: Modifier = Modifier
) {
    val snap = state.snapshot
    val settings = state.settings
    var expandedDayIdx by remember { mutableStateOf<Int?>(null) }

    PullToRefreshBox(
        isRefreshing = state.isLoading,
        onRefresh = onRefresh,
        modifier = modifier.fillMaxSize()
    ) {
        LazyColumn(
            modifier = Modifier.fillMaxSize(),
            contentPadding = PaddingValues(horizontal = 16.dp, vertical = 12.dp),
            verticalArrangement = Arrangement.spacedBy(14.dp)
        ) {
            if (snap.errorMessage != null) {
                item {
                    Surface(
                        shape = RoundedCornerShape(16.dp),
                        color = MaterialTheme.colorScheme.error.copy(alpha = 0.14f),
                        border = BorderStroke(1.dp, MaterialTheme.colorScheme.error.copy(alpha = 0.35f))
                    ) {
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .padding(14.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(12.dp)
                        ) {
                            Icon(Icons.Rounded.CloudOff, contentDescription = null, tint = MaterialTheme.colorScheme.error)
                            Text(
                                text = if (snap.current.valid) "Showing previous forecast. ${snap.errorMessage}" else snap.errorMessage,
                                style = MaterialTheme.typography.bodyMedium,
                                modifier = Modifier.weight(1f)
                            )
                            TextButton(onClick = onRefresh) { Text("Retry") }
                        }
                    }
                }
            }

            if (state.alertsUnavailable) {
                item { Text("Weather alerts unavailable. Try refreshing.", color = MaterialTheme.colorScheme.error) }
            }

            // Active Weather Alerts
            if (snap.alerts.isNotEmpty()) {
                item {
                    AlertsBannerSection(alerts = snap.alerts)
                }
            }

            // Hero Current Conditions Card
            if (snap.current.valid || snap.errorMessage == null) item {
                HeroWeatherCard(
                    snapshot = snap,
                    settings = settings
                )
            }

            // Optional "Abuse Me" Snarky Commentary Card
            if (settings.snarkyMode) {
                item {
                    val line = WeatherUtils.snarkyCommentary(
                        snap.current,
                        snap.alerts.isNotEmpty(),
                        state.snarkyVariant
                    )
                    Surface(
                        shape = RoundedCornerShape(20.dp),
                        color = MaterialTheme.colorScheme.surface,
                        border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline.copy(alpha = 0.55f))
                    ) {
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .padding(16.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(12.dp)
                        ) {
                            Column(modifier = Modifier.weight(1f)) {
                                Text(
                                    text = "ABUSE ME",
                                    style = MaterialTheme.typography.labelSmall,
                                    color = MaterialTheme.colorScheme.secondary,
                                    fontWeight = FontWeight.Bold
                                )
                                Spacer(Modifier.height(4.dp))
                                Text(
                                    text = line,
                                    style = MaterialTheme.typography.bodyMedium,
                                    fontStyle = FontStyle.Italic
                                )
                            }
                            FilledTonalButton(
                                onClick = onNextSnark,
                                contentPadding = PaddingValues(horizontal = 12.dp, vertical = 8.dp)
                            ) {
                                Text("Again", style = MaterialTheme.typography.labelMedium)
                            }
                        }
                    }
                }
            }

            // 2x3 Atmospheric Metrics Grid
            if (snap.current.valid) {
                item {
                    MetricsGrid(current = snap.current, settings = settings)
                }
            }

            // Daylight Progress Arc
            val today = snap.daily.firstOrNull()
            if (today != null) {
                val daylight = WeatherUtils.calculateDaylightInfo(
                    today.sunriseIso,
                    today.sunsetIso,
                    snap.current.observedAtIso
                )
                if (daylight != null) {
                    item {
                        SectionCard {
                            DaylightArcView(daylight = daylight)
                        }
                    }
                }
            }

            // Hourly Temperature & Precip Chart + Horizontal Strip
            if (snap.hourly.isNotEmpty()) {
                item {
                    SectionCard {
                        HourlyTempPrecipChart(
                            hourly = snap.hourly,
                            tempUnit = settings.tempUnit
                        )
                        Spacer(Modifier.height(14.dp))
                        HorizontalDivider(color = MaterialTheme.colorScheme.outline.copy(alpha = 0.35f))
                        Spacer(Modifier.height(12.dp))
                        LazyRow(
                            horizontalArrangement = Arrangement.spacedBy(10.dp)
                        ) {
                            itemsIndexed(snap.hourly.take(24)) { index, hour ->
                                HourlyItemTile(
                                    hour = hour,
                                    isNow = index == 0,
                                    tempUnit = settings.tempUnit
                                )
                            }
                        }
                    }
                }
            }

            // 7-Day Forecast
            if (snap.daily.isNotEmpty()) {
                item {
                    val weekMin = snap.daily.minOf { it.tempMinC }
                    val weekMax = snap.daily.maxOf { it.tempMaxC }
                    SectionCard {
                        Text(
                            text = "7-Day Forecast",
                            style = MaterialTheme.typography.titleMedium
                        )
                        Spacer(Modifier.height(10.dp))
                        snap.daily.forEachIndexed { idx, day ->
                            DailyForecastRow(
                                day = day,
                                index = idx,
                                weekMinC = weekMin,
                                weekMaxC = weekMax,
                                settings = settings,
                                expanded = expandedDayIdx == idx,
                                onToggle = {
                                    expandedDayIdx = if (expandedDayIdx == idx) null else idx
                                }
                            )
                            if (idx < snap.daily.lastIndex) {
                                HorizontalDivider(
                                    modifier = Modifier.padding(vertical = 6.dp),
                                    color = MaterialTheme.colorScheme.outline.copy(alpha = 0.25f)
                                )
                            }
                        }
                    }
                }
            }

            item { Spacer(Modifier.height(16.dp)) }
        }
    }
}

@Composable
private fun HeroWeatherCard(
    snapshot: WeatherSnapshot,
    settings: AppSettings
) {
    val cur = snapshot.current
    val today = snapshot.daily.firstOrNull()
    val isDark = MaterialTheme.colorScheme.background.red < 0.3f

    val gradientColors = when {
        !cur.valid -> if (isDark) listOf(Color(0xFF152238), Color(0xFF0F192B)) else listOf(Color(0xFFDBEAFE), Color(0xFFEFF6FF))
        WeatherUtils.weatherCodeCategory(cur.weatherCode) == WeatherCategory.Thunderstorm ->
            if (isDark) listOf(Color(0xFF231F3D), Color(0xFF141B2D)) else listOf(Color(0xFFD8D6F5), Color(0xFFE8EEF8))
        !cur.isDay ->
            if (isDark) listOf(Color(0xFF121D38), Color(0xFF0D1426)) else listOf(Color(0xFFD4E3F8), Color(0xFFEAF2FC))
        else ->
            if (isDark) listOf(Color(0xFF123254), Color(0xFF111D32)) else listOf(Color(0xFFCDE7FF), Color(0xFFEBF5FF))
    }

    Surface(
        shape = RoundedCornerShape(26.dp),
        border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline.copy(alpha = 0.55f))
    ) {
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .background(Brush.linearGradient(gradientColors))
                .padding(horizontal = 22.dp, vertical = 22.dp)
        ) {
            if (!cur.valid) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(16.dp)
                ) {
                    CircularProgressIndicator(modifier = Modifier.size(32.dp), strokeWidth = 3.dp)
                    Column {
                        Text(
                            text = snapshot.location.displayName(),
                            style = MaterialTheme.typography.titleLarge
                        )
                        Text(
                            text = "Fetching latest atmospheric data…",
                            style = MaterialTheme.typography.bodyMedium,
                            color = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                    }
                }
            } else {
                Column(modifier = Modifier.fillMaxWidth()) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Column(modifier = Modifier.weight(1f)) {
                            Text(
                                text = WeatherUtils.formatTemp(cur.temperatureC, settings.tempUnit, includeSymbol = false),
                                style = MaterialTheme.typography.displayLarge
                            )
                            Text(
                                text = WeatherUtils.weatherCodeDescription(cur.weatherCode),
                                style = MaterialTheme.typography.titleLarge,
                                color = MaterialTheme.colorScheme.onSurface
                            )
                            Spacer(Modifier.height(4.dp))
                            val hiLo = if (today != null) {
                                "  •  H: ${WeatherUtils.formatTemp(today.tempMaxC, settings.tempUnit, false)}  L: ${WeatherUtils.formatTemp(today.tempMinC, settings.tempUnit, false)}"
                            } else ""
                            Text(
                                text = "Feels like ${WeatherUtils.formatTemp(cur.apparentTempC, settings.tempUnit, false)}$hiLo",
                                style = MaterialTheme.typography.bodyMedium,
                                color = MaterialTheme.colorScheme.onSurfaceVariant
                            )
                        }
                        WeatherIcon(
                            wmoCode = cur.weatherCode,
                            isDay = cur.isDay,
                            size = 86.dp
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun AlertsBannerSection(alerts: List<WeatherAlert>) {
    var expandedId by remember { mutableStateOf<String?>(null) }
    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        alerts.forEach { alert ->
            val accent = when (alert.severity.lowercase()) {
                "extreme" -> FairweatherColors.AlertExtreme
                "severe" -> FairweatherColors.AlertSevere
                "minor" -> FairweatherColors.AlertMinor
                else -> FairweatherColors.AlertModerate
            }
            val isExpanded = expandedId == alert.id
            Surface(
                shape = RoundedCornerShape(18.dp),
                color = accent.copy(alpha = 0.14f),
                border = BorderStroke(1.dp, accent.copy(alpha = 0.45f)),
                modifier = Modifier
                    .fillMaxWidth()
                    .clickable { expandedId = if (isExpanded) null else alert.id }
            ) {
                Column(modifier = Modifier.padding(14.dp)) {
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        Icon(Icons.Rounded.WarningAmber, contentDescription = null, tint = accent)
                        Column(modifier = Modifier.weight(1f)) {
                            Text(
                                text = alert.event,
                                style = MaterialTheme.typography.titleMedium,
                                color = accent
                            )
                            if (alert.headline.isNotBlank() && alert.headline != alert.event) {
                                Text(
                                    text = alert.headline,
                                    style = MaterialTheme.typography.labelMedium,
                                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                                    maxLines = if (isExpanded) 6 else 2,
                                    overflow = TextOverflow.Ellipsis
                                )
                            }
                        }
                        Icon(
                            imageVector = if (isExpanded) Icons.Rounded.ExpandLess else Icons.Rounded.ExpandMore,
                            contentDescription = "Toggle alert details",
                            tint = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                    }
                    AnimatedVisibility(visible = isExpanded) {
                        Column(modifier = Modifier.padding(top = 10.dp)) {
                            if (alert.areaDesc.isNotBlank()) {
                                Text(
                                    text = "Areas: ${alert.areaDesc}",
                                    style = MaterialTheme.typography.labelMedium,
                                    color = MaterialTheme.colorScheme.onSurfaceVariant
                                )
                                Spacer(Modifier.height(6.dp))
                            }
                            if (alert.description.isNotBlank()) {
                                Text(
                                    text = alert.description,
                                    style = MaterialTheme.typography.bodyMedium
                                )
                            }
                            if (alert.instruction.isNotBlank()) {
                                Spacer(Modifier.height(8.dp))
                                Text(
                                    text = "Precautions: ${alert.instruction}",
                                    style = MaterialTheme.typography.bodyMedium,
                                    fontWeight = FontWeight.Medium
                                )
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun MetricsGrid(
    current: CurrentConditions,
    settings: AppSettings
) {
    val dewPointC = WeatherUtils.calculateDewPointC(current.temperatureC, current.humidityPercent)
    val items = listOf(
        Triple(
            Icons.Rounded.Air,
            "Wind",
            WeatherUtils.formatWind(current.windSpeedKmh, current.windDirectionDeg, settings.windUnit) to
                "Gusts ${WeatherUtils.formatWindSpeed(current.windGustsKmh, settings.windUnit)}"
        ),
        Triple(
            Icons.Rounded.WaterDrop,
            "Humidity",
            "${current.humidityPercent}%" to
                "Dew pt ${WeatherUtils.formatTemp(dewPointC, settings.tempUnit, false)}"
        ),
        Triple(
            Icons.Rounded.WbSunny,
            "UV Index",
            "${current.uvIndex.roundToInt()}" to WeatherUtils.uvIndexCategory(current.uvIndex)
        ),
        Triple(
            Icons.Rounded.Speed,
            "Pressure",
            WeatherUtils.formatPressure(current.pressureHpa, settings.pressureUnit) to "Sea-level MSL"
        ),
        Triple(
            Icons.Rounded.Visibility,
            "Visibility",
            WeatherUtils.formatVisibility(current.visibilityMeters, settings.tempUnit) to
                "Clouds ${current.cloudCoverPercent}%"
        ),
        Triple(
            Icons.Rounded.Umbrella,
            "Precipitation",
            WeatherUtils.formatPrecip(current.precipitationMm, settings.tempUnit) to "Current rate"
        )
    )

    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
        items.chunked(2).forEach { rowItems ->
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                rowItems.forEach { (icon, title, values) ->
                    MetricTile(
                        icon = icon,
                        title = title,
                        value = values.first,
                        subtitle = values.second,
                        modifier = Modifier.weight(1f)
                    )
                }
            }
        }
    }
}

@Composable
private fun MetricTile(
    icon: ImageVector,
    title: String,
    value: String,
    subtitle: String,
    modifier: Modifier = Modifier
) {
    Surface(
        modifier = modifier,
        shape = RoundedCornerShape(18.dp),
        color = MaterialTheme.colorScheme.surface,
        border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline.copy(alpha = 0.45f))
    ) {
        Column(modifier = Modifier.padding(14.dp)) {
            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(6.dp)
            ) {
                Icon(
                    imageVector = icon,
                    contentDescription = null,
                    modifier = Modifier.size(16.dp),
                    tint = MaterialTheme.colorScheme.primary
                )
                Text(
                    text = title.uppercase(),
                    style = MaterialTheme.typography.labelSmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant
                )
            }
            Spacer(Modifier.height(6.dp))
            Text(
                text = value,
                style = MaterialTheme.typography.titleLarge,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
            Text(
                text = subtitle,
                style = MaterialTheme.typography.labelSmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
        }
    }
}

@Composable
private fun HourlyItemTile(
    hour: HourlyForecast,
    isNow: Boolean,
    tempUnit: TempUnit
) {
    Surface(
        shape = RoundedCornerShape(16.dp),
        color = if (isNow) MaterialTheme.colorScheme.primaryContainer.copy(alpha = 0.6f)
        else MaterialTheme.colorScheme.surfaceVariant.copy(alpha = 0.45f),
        border = if (isNow) BorderStroke(1.dp, MaterialTheme.colorScheme.primary.copy(alpha = 0.55f)) else null
    ) {
        Column(
            modifier = Modifier
                .width(64.dp)
                .padding(vertical = 10.dp, horizontal = 6.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            Text(
                text = if (isNow) "Now" else WeatherUtils.formatHourLabel(hour.timeIso),
                style = MaterialTheme.typography.labelSmall,
                fontWeight = if (isNow) FontWeight.Bold else FontWeight.Medium,
                color = if (isNow) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurfaceVariant
            )
            WeatherIcon(
                wmoCode = hour.weatherCode,
                isDay = hour.isDay,
                size = 28.dp
            )
            Text(
                text = WeatherUtils.formatTemp(hour.temperatureC, tempUnit, includeSymbol = false),
                style = MaterialTheme.typography.titleMedium
            )
            Text(
                text = if (hour.precipProbability > 0) "${hour.precipProbability}%" else " ",
                style = MaterialTheme.typography.labelSmall,
                color = Color(0xFF38BDF8)
            )
        }
    }
}

@Composable
private fun DailyForecastRow(
    day: DailyForecast,
    index: Int,
    weekMinC: Double,
    weekMaxC: Double,
    settings: AppSettings,
    expanded: Boolean,
    onToggle: () -> Unit
) {
    val span = (weekMaxC - weekMinC).coerceAtLeast(1.0)
    val startFrac = ((day.tempMinC - weekMinC) / span).toFloat().coerceIn(0f, 1f)
    val endFrac = ((day.tempMaxC - weekMinC) / span).toFloat().coerceIn(startFrac + 0.08f, 1f)

    Column(
        modifier = Modifier
            .fillMaxWidth()
            .clickable { onToggle() }
            .padding(vertical = 6.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Column(modifier = Modifier.width(66.dp)) {
                Text(
                    text = WeatherUtils.formatDayName(day.dateIso, index),
                    style = MaterialTheme.typography.bodyMedium,
                    fontWeight = if (index == 0) FontWeight.Bold else FontWeight.SemiBold
                )
                Text(
                    text = WeatherUtils.formatShortDate(day.dateIso),
                    style = MaterialTheme.typography.labelSmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant
                )
            }
            WeatherIcon(
                wmoCode = day.weatherCode,
                isDay = true,
                size = 30.dp
            )
            Spacer(Modifier.width(8.dp))
            Text(
                text = if (day.precipProbMax >= 10) "${day.precipProbMax}%" else "",
                style = MaterialTheme.typography.labelSmall,
                color = Color(0xFF38BDF8),
                modifier = Modifier.width(34.dp)
            )
            Text(
                text = WeatherUtils.formatTemp(day.tempMinC, settings.tempUnit, includeSymbol = false),
                style = MaterialTheme.typography.bodyMedium,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
                modifier = Modifier.width(34.dp)
            )
            // Custom temperature range bar
            Box(
                modifier = Modifier
                    .weight(1f)
                    .height(6.dp)
                    .clip(CircleShape)
                    .background(MaterialTheme.colorScheme.surfaceVariant)
            ) {
                BoxWithConstraints(modifier = Modifier.fillMaxSize()) {
                    val leftDp = maxWidth * startFrac
                    val widthDp = (maxWidth * (endFrac - startFrac)).coerceAtLeast(8.dp)
                    Box(
                        modifier = Modifier
                            .offset(x = leftDp)
                            .width(widthDp)
                            .fillMaxHeight()
                            .clip(CircleShape)
                            .background(
                                Brush.horizontalGradient(
                                    listOf(Color(0xFF38BDF8), Color(0xFFFBBF24), Color(0xFFFB923C))
                                )
                            )
                    )
                }
            }
            Spacer(Modifier.width(8.dp))
            Text(
                text = WeatherUtils.formatTemp(day.tempMaxC, settings.tempUnit, includeSymbol = false),
                style = MaterialTheme.typography.bodyMedium,
                fontWeight = FontWeight.SemiBold,
                modifier = Modifier.width(36.dp)
            )
        }

        AnimatedVisibility(visible = expanded) {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(top = 10.dp, start = 4.dp, end = 4.dp),
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Text(
                    text = WeatherUtils.weatherCodeDescription(day.weatherCode),
                    style = MaterialTheme.typography.labelMedium,
                    color = MaterialTheme.colorScheme.onSurfaceVariant
                )
                Text(
                    text = "Wind ${WeatherUtils.formatWindSpeed(day.windSpeedMaxKmh, settings.windUnit)}  •  UV ${day.uvIndexMax.roundToInt()}  •  ${WeatherUtils.formatPrecip(day.precipSumMm, settings.tempUnit)}",
                    style = MaterialTheme.typography.labelSmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant
                )
            }
        }
    }
}

@Composable
fun SectionCard(
    modifier: Modifier = Modifier,
    content: @Composable ColumnScope.() -> Unit
) {
    Surface(
        modifier = modifier.fillMaxWidth(),
        shape = RoundedCornerShape(22.dp),
        color = MaterialTheme.colorScheme.surface,
        border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline.copy(alpha = 0.45f))
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .padding(16.dp),
            content = content
        )
    }
}
