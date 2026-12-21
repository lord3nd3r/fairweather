package io.github.lord3nd3r.fairweather.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.*
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import io.github.lord3nd3r.fairweather.model.*
import io.github.lord3nd3r.fairweather.util.WeatherUtils
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.roundToInt
import kotlin.math.sin

@Composable
fun HourlyTempPrecipChart(
    hourly: List<HourlyForecast>,
    tempUnit: TempUnit,
    modifier: Modifier = Modifier
) {
    val slice = hourly.take(24)
    if (slice.size < 2) return

    val temps = slice.map { WeatherUtils.formatTempValue(it.temperatureC, tempUnit) }
    val minT = temps.min()
    val maxT = temps.max()
    val range = (maxT - minT).coerceAtLeast(4.0)
    val lineColor = MaterialTheme.colorScheme.primary
    val precipColor = Color(0xFF38BDF8)
    val gridColor = MaterialTheme.colorScheme.outline.copy(alpha = 0.35f)

    Column(modifier = modifier.fillMaxWidth()) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text(
                text = "24-Hour Temperature & Rain Chance",
                style = MaterialTheme.typography.titleMedium
            )
            Text(
                text = "${minT.roundToInt()}° – ${maxT.roundToInt()}${tempUnit.symbol}",
                style = MaterialTheme.typography.labelMedium,
                color = MaterialTheme.colorScheme.onSurfaceVariant
            )
        }
        Spacer(Modifier.height(10.dp))

        Canvas(
            modifier = Modifier
                .fillMaxWidth()
                .height(132.dp)
        ) {
            val w = size.width
            val h = size.height
            val padTop = 14f
            val padBottom = 10f
            val chartH = h - padTop - padBottom
            val stepX = w / (slice.size - 1).coerceAtLeast(1)

            // Subtle horizontal guide lines
            for (g in 0..2) {
                val gy = padTop + chartH * (g / 2f)
                drawLine(
                    color = gridColor,
                    start = Offset(0f, gy),
                    end = Offset(w, gy),
                    strokeWidth = 1.5f
                )
            }

            // Precipitation probability bars at the bottom
            val barW = (stepX * 0.48f).coerceIn(4f, 16f)
            slice.forEachIndexed { idx, item ->
                if (item.precipProbability > 0) {
                    val barH = chartH * 0.42f * (item.precipProbability / 100f)
                    val cx = idx * stepX
                    drawRoundRect(
                        color = precipColor.copy(alpha = 0.28f),
                        topLeft = Offset(cx - barW / 2f, h - padBottom - barH),
                        size = Size(barW, barH),
                        cornerRadius = CornerRadius(4f, 4f)
                    )
                }
            }

            // Temperature curve points
            val pts = temps.mapIndexed { idx, t ->
                val norm = ((t - minT) / range).toFloat()
                Offset(
                    x = idx * stepX,
                    y = padTop + chartH * (1f - norm * 0.85f - 0.08f)
                )
            }

            val linePath = Path().apply {
                moveTo(pts.first().x, pts.first().y)
                for (i in 1 until pts.size) {
                    val prev = pts[i - 1]
                    val cur = pts[i]
                    val midX = (prev.x + cur.x) / 2f
                    cubicTo(midX, prev.y, midX, cur.y, cur.x, cur.y)
                }
            }

            val fillPath = Path().apply {
                addPath(linePath)
                lineTo(pts.last().x, h - padBottom)
                lineTo(pts.first().x, h - padBottom)
                close()
            }

            drawPath(
                path = fillPath,
                brush = Brush.verticalGradient(
                    colors = listOf(lineColor.copy(alpha = 0.28f), Color.Transparent),
                    startY = padTop,
                    endY = h - padBottom
                )
            )
            drawPath(
                path = linePath,
                color = lineColor,
                style = Stroke(width = 5f, cap = StrokeCap.Round)
            )

            // Highlight current point and peak point
            val maxIdx = temps.indices.maxByOrNull { temps[it] } ?: 0
            drawCircle(lineColor, 7f, pts.first())
            drawCircle(Color.White, 3.5f, pts.first())
            if (maxIdx != 0) {
                drawCircle(Color(0xFFFBBF24), 6f, pts[maxIdx])
            }
        }

        Spacer(Modifier.height(4.dp))
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            listOf(0, 6, 12, 18, slice.lastIndex).distinct().forEach { idx ->
                Text(
                    text = if (idx == 0) "Now" else WeatherUtils.formatHourLabel(slice[idx].timeIso),
                    style = MaterialTheme.typography.labelSmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant
                )
            }
        }
    }
}

@Composable
fun DaylightArcView(
    daylight: DaylightInfo,
    modifier: Modifier = Modifier
) {
    val trackColor = MaterialTheme.colorScheme.outline.copy(alpha = 0.45f)
    val arcColor = Color(0xFFFBBF24)
    val horizonColor = MaterialTheme.colorScheme.outline.copy(alpha = 0.35f)

    Column(modifier = modifier.fillMaxWidth()) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text(
                text = "Sun & Daylight",
                style = MaterialTheme.typography.titleMedium
            )
            Text(
                text = daylight.dayLengthText,
                style = MaterialTheme.typography.labelMedium,
                color = MaterialTheme.colorScheme.onSurfaceVariant
            )
        }
        Spacer(Modifier.height(8.dp))

        Canvas(
            modifier = Modifier
                .fillMaxWidth()
                .height(86.dp)
        ) {
            val w = size.width
            val h = size.height
            val padX = 28f
            val baseY = h - 14f
            val radiusX = (w - padX * 2f) / 2f
            val radiusY = (h - 28f).coerceAtLeast(32f)
            val centerX = w / 2f

            // Horizon line
            drawLine(
                color = horizonColor,
                start = Offset(padX * 0.5f, baseY),
                end = Offset(w - padX * 0.5f, baseY),
                strokeWidth = 2f
            )

            // Dashed full daylight arc
            val arcRectTopLeft = Offset(centerX - radiusX, baseY - radiusY)
            val arcSize = Size(radiusX * 2f, radiusY * 2f)
            drawArc(
                color = trackColor,
                startAngle = 180f,
                sweepAngle = 180f,
                useCenter = false,
                topLeft = arcRectTopLeft,
                size = arcSize,
                style = Stroke(
                    width = 5f,
                    cap = StrokeCap.Round,
                    pathEffect = PathEffect.dashPathEffect(floatArrayOf(10f, 10f))
                )
            )

            // Elapsed sunlit arc
            val sweep = 180f * daylight.progress.coerceIn(0f, 1f)
            if (sweep > 1f) {
                drawArc(
                    brush = Brush.horizontalGradient(
                        colors = listOf(Color(0xFFF59E0B), Color(0xFFFDE047), Color(0xFFFB923C))
                    ),
                    startAngle = 180f,
                    sweepAngle = sweep,
                    useCenter = false,
                    topLeft = arcRectTopLeft,
                    size = arcSize,
                    style = Stroke(width = 6f, cap = StrokeCap.Round)
                )
            }

            // Current sun position dot along the ellipse
            val angleRad = PI * (1.0 - daylight.progress.coerceIn(0f, 1f))
            val sunX = centerX + (cos(angleRad) * radiusX).toFloat()
            val sunY = baseY - (sin(angleRad) * radiusY).toFloat()

            if (daylight.isDaylight) {
                drawCircle(
                    brush = Brush.radialGradient(
                        colors = listOf(Color(0x88FBBF24), Color.Transparent),
                        center = Offset(sunX, sunY),
                        radius = 26f
                    ),
                    radius = 26f,
                    center = Offset(sunX, sunY)
                )
                drawCircle(arcColor, 10f, Offset(sunX, sunY))
                drawCircle(Color.White, 4.5f, Offset(sunX, sunY))
            } else {
                drawCircle(Color(0xFF64748B), 7f, Offset(sunX, sunY))
            }
        }

        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Column {
                Text("Sunrise", style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                Text(daylight.sunriseLabel, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.SemiBold)
            }
            Text(
                text = daylight.statusText,
                style = MaterialTheme.typography.labelMedium,
                color = MaterialTheme.colorScheme.primary
            )
            Column(horizontalAlignment = Alignment.End) {
                Text("Sunset", style = MaterialTheme.typography.labelSmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
                Text(daylight.sunsetLabel, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.SemiBold)
            }
        }
    }
}

@Composable
fun KpBarChart(
    history: List<KpReading>,
    modifier: Modifier = Modifier
) {
    if (history.isEmpty()) return
    val gridColor = MaterialTheme.colorScheme.outline.copy(alpha = 0.35f)

    Column(modifier = modifier.fillMaxWidth()) {
        Canvas(
            modifier = Modifier
                .fillMaxWidth()
                .height(110.dp)
        ) {
            val w = size.width
            val h = size.height
            val padBottom = 8f
            val chartH = h - padBottom - 8f

            // Kp = 5 storm threshold line
            val stormY = h - padBottom - chartH * (5f / 9f)
            drawLine(
                color = Color(0xFFF97316).copy(alpha = 0.45f),
                start = Offset(0f, stormY),
                end = Offset(w, stormY),
                strokeWidth = 2f,
                pathEffect = PathEffect.dashPathEffect(floatArrayOf(8f, 8f))
            )
            drawLine(
                color = gridColor,
                start = Offset(0f, h - padBottom),
                end = Offset(w, h - padBottom),
                strokeWidth = 1.5f
            )

            val slotW = w / history.size
            val barW = (slotW * 0.58f).coerceIn(8f, 28f)
            history.forEachIndexed { idx, reading ->
                val norm = (reading.kp / 9.0).coerceIn(0.05, 1.0).toFloat()
                val barH = chartH * norm
                val x = idx * slotW + (slotW - barW) / 2f
                val color = when {
                    reading.kp >= 7.0 -> Color(0xFFEF4444)
                    reading.kp >= 5.0 -> Color(0xFFF97316)
                    reading.kp >= 4.0 -> Color(0xFFFACC15)
                    else -> Color(0xFF22C55E)
                }
                drawRoundRect(
                    color = color,
                    topLeft = Offset(x, h - padBottom - barH),
                    size = Size(barW, barH),
                    cornerRadius = CornerRadius(6f, 6f)
                )
            }
        }
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Text(
                text = "Recent 3-hour Kp readings",
                style = MaterialTheme.typography.labelSmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant
            )
            Text(
                text = "Dashed line: G1 Storm (Kp 5)",
                style = MaterialTheme.typography.labelSmall,
                color = Color(0xFFF97316)
            )
        }
    }
}
