package io.github.lord3nd3r.fairweather.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import io.github.lord3nd3r.fairweather.model.WeatherCategory
import io.github.lord3nd3r.fairweather.util.WeatherUtils
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

@Composable
fun WeatherIcon(
    wmoCode: Int,
    isDay: Boolean = true,
    size: Dp = 48.dp,
    modifier: Modifier = Modifier
) {
    val category = WeatherUtils.weatherCodeCategory(wmoCode)
    Canvas(modifier = modifier.size(size)) {
        val w = this.size.width
        val h = this.size.height
        when (category) {
            WeatherCategory.Clear -> {
                if (isDay) drawSun(Offset(w * 0.5f, h * 0.5f), w * 0.24f)
                else drawMoon(Offset(w * 0.5f, h * 0.5f), w * 0.27f)
            }
            WeatherCategory.PartlyCloudy -> {
                if (isDay) drawSun(Offset(w * 0.36f, h * 0.36f), w * 0.17f)
                else drawMoon(Offset(w * 0.36f, h * 0.35f), w * 0.18f)
                drawCloud(Offset(w * 0.55f, h * 0.62f), w * 0.34f, Color(0xFFF1F5F9), Color(0xFFCBD5E1))
            }
            WeatherCategory.Overcast -> {
                drawCloud(Offset(w * 0.43f, h * 0.44f), w * 0.28f, Color(0xFF94A3B8), Color(0xFF64748B))
                drawCloud(Offset(w * 0.55f, h * 0.58f), w * 0.35f, Color(0xFFE2E8F0), Color(0xFF94A3B8))
            }
            WeatherCategory.Fog -> {
                drawCloud(Offset(w * 0.5f, h * 0.42f), w * 0.32f, Color(0xFFCBD5E1), Color(0xFF94A3B8))
                val stroke = w * 0.06f
                for (i in 0..2) {
                    val y = h * (0.68f + i * 0.11f)
                    val xInset = if (i == 1) w * 0.16f else w * 0.22f
                    drawLine(
                        color = Color(0xFF94A3B8).copy(alpha = 0.85f),
                        start = Offset(xInset, y),
                        end = Offset(w - xInset, y),
                        strokeWidth = stroke,
                        cap = StrokeCap.Round
                    )
                }
            }
            WeatherCategory.Drizzle -> {
                drawCloud(Offset(w * 0.5f, h * 0.43f), w * 0.34f, Color(0xFFE2E8F0), Color(0xFF94A3B8))
                drawRainDrops(w, h, count = 3, heavy = false)
            }
            WeatherCategory.Rain, WeatherCategory.Showers -> {
                drawCloud(Offset(w * 0.5f, h * 0.41f), w * 0.35f, Color(0xFFCBD5E1), Color(0xFF64748B))
                drawRainDrops(w, h, count = 4, heavy = true)
            }
            WeatherCategory.FreezingRain -> {
                drawCloud(Offset(w * 0.5f, h * 0.41f), w * 0.35f, Color(0xFFBAE6FD), Color(0xFF64748B))
                drawRainDrops(w, h, count = 3, heavy = true, color = Color(0xFF7DD3FC))
                drawSnowDots(w, h, offsetX = w * 0.06f)
            }
            WeatherCategory.Snow -> {
                drawCloud(Offset(w * 0.5f, h * 0.42f), w * 0.35f, Color(0xFFF1F5F9), Color(0xFFCBD5E1))
                drawSnowDots(w, h, offsetX = 0f)
            }
            WeatherCategory.Thunderstorm -> {
                drawCloud(Offset(w * 0.5f, h * 0.39f), w * 0.36f, Color(0xFF94A3B8), Color(0xFF475569))
                val bolt = Path().apply {
                    moveTo(w * 0.52f, h * 0.54f)
                    lineTo(w * 0.40f, h * 0.74f)
                    lineTo(w * 0.51f, h * 0.74f)
                    lineTo(w * 0.45f, h * 0.92f)
                    lineTo(w * 0.63f, h * 0.68f)
                    lineTo(w * 0.52f, h * 0.68f)
                    close()
                }
                drawPath(bolt, Color(0xFFFACC15))
            }
            WeatherCategory.Unknown -> {
                drawCloud(Offset(w * 0.5f, h * 0.52f), w * 0.34f, Color(0xFFCBD5E1), Color(0xFF94A3B8))
            }
        }
    }
}

private fun DrawScope.drawSun(center: Offset, radius: Float) {
    // Soft glow
    drawCircle(
        brush = Brush.radialGradient(
            colors = listOf(Color(0x66FBBF24), Color.Transparent),
            center = center,
            radius = radius * 1.9f
        ),
        radius = radius * 1.9f,
        center = center
    )
    // Rays
    val rayStart = radius * 1.26f
    val rayEnd = radius * 1.62f
    for (i in 0 until 8) {
        val angle = i * (PI / 4.0)
        val sx = center.x + (cos(angle) * rayStart).toFloat()
        val sy = center.y + (sin(angle) * rayStart).toFloat()
        val ex = center.x + (cos(angle) * rayEnd).toFloat()
        val ey = center.y + (sin(angle) * rayEnd).toFloat()
        drawLine(
            color = Color(0xFFFBBF24),
            start = Offset(sx, sy),
            end = Offset(ex, ey),
            strokeWidth = radius * 0.22f,
            cap = StrokeCap.Round
        )
    }
    // Sun body
    drawCircle(
        brush = Brush.radialGradient(
            colors = listOf(Color(0xFFFEF08A), Color(0xFFF59E0B)),
            center = Offset(center.x - radius * 0.25f, center.y - radius * 0.25f),
            radius = radius * 1.3f
        ),
        radius = radius,
        center = center
    )
}

private fun DrawScope.drawMoon(center: Offset, radius: Float) {
    drawCircle(
        brush = Brush.radialGradient(
            colors = listOf(Color(0x44BAE6FD), Color.Transparent),
            center = center,
            radius = radius * 1.7f
        ),
        radius = radius * 1.7f,
        center = center
    )
    val path = Path().apply {
        addOval(androidx.compose.ui.geometry.Rect(center - Offset(radius, radius), Size(radius * 2, radius * 2)))
    }
    val cutout = Path().apply {
        val c2 = Offset(center.x + radius * 0.48f, center.y - radius * 0.26f)
        val r2 = radius * 0.85f
        addOval(androidx.compose.ui.geometry.Rect(c2 - Offset(r2, r2), Size(r2 * 2, r2 * 2)))
    }
    val crescent = Path.combine(androidx.compose.ui.graphics.PathOperation.Difference, path, cutout)
    drawPath(
        path = crescent,
        brush = Brush.linearGradient(
            colors = listOf(Color(0xFFE0F2FE), Color(0xFF7DD3FC)),
            start = Offset(center.x - radius, center.y - radius),
            end = Offset(center.x + radius, center.y + radius)
        )
    )
    // Tiny sparkle star
    drawCircle(Color(0xFFBAE6FD), radius * 0.12f, Offset(center.x + radius * 0.65f, center.y - radius * 0.65f))
}

private fun DrawScope.drawCloud(center: Offset, halfWidth: Float, topColor: Color, bottomColor: Color) {
    val h = halfWidth * 0.62f
    val brush = Brush.verticalGradient(
        colors = listOf(topColor, bottomColor),
        startY = center.y - h,
        endY = center.y + h * 0.6f
    )
    drawCircle(brush, halfWidth * 0.46f, Offset(center.x - halfWidth * 0.38f, center.y + h * 0.08f))
    drawCircle(brush, halfWidth * 0.56f, Offset(center.x - halfWidth * 0.04f, center.y - h * 0.18f))
    drawCircle(brush, halfWidth * 0.42f, Offset(center.x + halfWidth * 0.42f, center.y + h * 0.12f))
    drawRoundRect(
        brush = brush,
        topLeft = Offset(center.x - halfWidth * 0.78f, center.y - h * 0.05f),
        size = Size(halfWidth * 1.56f, h * 0.68f),
        cornerRadius = CornerRadius(h * 0.34f, h * 0.34f)
    )
}

private fun DrawScope.drawRainDrops(
    w: Float,
    h: Float,
    count: Int,
    heavy: Boolean,
    color: Color = Color(0xFF38BDF8)
) {
    val spacing = w * 0.52f / count
    val startX = w * 0.28f
    val dropLen = if (heavy) h * 0.18f else h * 0.11f
    val strokeW = w * 0.055f
    for (i in 0 until count) {
        val x = startX + i * spacing
        val y = h * (if (i % 2 == 0) 0.68f else 0.74f)
        drawLine(
            color = color,
            start = Offset(x, y),
            end = Offset(x - w * 0.05f, y + dropLen),
            strokeWidth = strokeW,
            cap = StrokeCap.Round
        )
    }
}

private fun DrawScope.drawSnowDots(w: Float, h: Float, offsetX: Float) {
    val r = w * 0.045f
    val pts = listOf(
        Offset(w * 0.32f + offsetX, h * 0.73f),
        Offset(w * 0.50f + offsetX, h * 0.78f),
        Offset(w * 0.68f + offsetX, h * 0.72f),
        Offset(w * 0.41f + offsetX, h * 0.87f),
        Offset(w * 0.60f + offsetX, h * 0.86f)
    )
    pts.forEach { pt ->
        drawCircle(Color(0xFFE0F2FE), r, pt)
    }
}

@Composable
fun MoonPhaseGraphic(
    phaseFraction: Double,
    size: Dp = 76.dp,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier.size(size)) {
        val r = this.size.minDimension * 0.44f
        val center = Offset(this.size.width / 2f, this.size.height / 2f)

        // Subtle outer glow
        drawCircle(
            brush = Brush.radialGradient(
                colors = listOf(Color(0x33E0F2FE), Color.Transparent),
                center = center,
                radius = r * 1.28f
            ),
            radius = r * 1.28f,
            center = center
        )

        // Dark lunar sphere
        drawCircle(Color(0xFF1E293B), r, center)

        // Illuminated limb approximation using vertical slices
        val phase = ((phaseFraction % 1.0) + 1.0) % 1.0
        val waxing = phase < 0.5
        val k = cos(2.0 * PI * phase).toFloat() // 1 at new, -1 at full
        val litColor = Color(0xFFF8FAFC)

        val steps = 48
        for (i in 0 until steps) {
            val yNorm = -1f + 2f * (i + 0.5f) / steps
            val xEdge = kotlin.math.sqrt((1f - yNorm * yNorm).coerceAtLeast(0f))
            val xTerm = xEdge * k
            val leftX = if (waxing) xTerm else -xEdge
            val rightX = if (waxing) xEdge else -xTerm
            if (rightX > leftX) {
                val yPx = center.y + yNorm * r
                drawLine(
                    color = litColor,
                    start = Offset(center.x + leftX * r, yPx),
                    end = Offset(center.x + rightX * r, yPx),
                    strokeWidth = (2f * r / steps) + 1.2f
                )
            }
        }

        // Crisp rim
        drawCircle(
            color = Color(0xFF64748B).copy(alpha = 0.45f),
            radius = r,
            center = center,
            style = Stroke(width = 1.5f)
        )
    }
}

enum class DonateBrand { PAYPAL, CASHAPP, VENMO, BITCOIN }

@Composable
fun DonateBrandIcon(
    brand: DonateBrand,
    accentColor: Color,
    size: Dp = 24.dp,
    modifier: Modifier = Modifier
) {
    Canvas(modifier = modifier.size(size)) {
        val w = this.size.width
        val h = this.size.height
        val stroke = Stroke(width = w * 0.11f, cap = StrokeCap.Round, join = StrokeJoin.Round)
        when (brand) {
            DonateBrand.PAYPAL -> {
                // Stylized layered P monogram
                val p = Path().apply {
                    moveTo(w * 0.28f, h * 0.84f)
                    lineTo(w * 0.40f, h * 0.18f)
                    lineTo(w * 0.66f, h * 0.18f)
                    cubicTo(w * 0.82f, h * 0.18f, w * 0.84f, h * 0.48f, w * 0.62f, h * 0.50f)
                    lineTo(w * 0.36f, h * 0.50f)
                }
                drawPath(p, accentColor, style = stroke)
                val p2 = Path().apply {
                    moveTo(w * 0.46f, h * 0.64f)
                    lineTo(w * 0.68f, h * 0.64f)
                    cubicTo(w * 0.80f, h * 0.64f, w * 0.82f, h * 0.38f, w * 0.68f, h * 0.36f)
                }
                drawPath(p2, accentColor.copy(alpha = 0.6f), style = stroke)
            }
            DonateBrand.CASHAPP -> {
                // Clean $ glyph
                drawLine(accentColor, Offset(w * 0.5f, h * 0.14f), Offset(w * 0.5f, h * 0.86f), w * 0.1f, StrokeCap.Round)
                val s = Path().apply {
                    moveTo(w * 0.70f, h * 0.30f)
                    cubicTo(w * 0.68f, h * 0.20f, w * 0.32f, h * 0.20f, w * 0.32f, h * 0.36f)
                    cubicTo(w * 0.32f, h * 0.50f, w * 0.70f, h * 0.48f, w * 0.70f, h * 0.64f)
                    cubicTo(w * 0.70f, h * 0.80f, w * 0.32f, h * 0.80f, w * 0.30f, h * 0.68f)
                }
                drawPath(s, accentColor, style = stroke)
            }
            DonateBrand.VENMO -> {
                // Crisp V glyph
                val v = Path().apply {
                    moveTo(w * 0.22f, h * 0.24f)
                    lineTo(w * 0.46f, h * 0.80f)
                    lineTo(w * 0.78f, h * 0.22f)
                }
                drawPath(v, accentColor, style = stroke)
            }
            DonateBrand.BITCOIN -> {
                // Clean Bitcoin B glyph
                drawLine(accentColor, Offset(w * 0.42f, h * 0.12f), Offset(w * 0.42f, h * 0.88f), w * 0.09f, StrokeCap.Round)
                drawLine(accentColor, Offset(w * 0.56f, h * 0.12f), Offset(w * 0.56f, h * 0.88f), w * 0.09f, StrokeCap.Round)
                val b = Path().apply {
                    moveTo(w * 0.30f, h * 0.22f)
                    lineTo(w * 0.60f, h * 0.22f)
                    cubicTo(w * 0.76f, h * 0.22f, w * 0.76f, h * 0.48f, w * 0.58f, h * 0.49f)
                    lineTo(w * 0.30f, h * 0.49f)
                    moveTo(w * 0.58f, h * 0.49f)
                    cubicTo(w * 0.80f, h * 0.50f, w * 0.80f, h * 0.78f, w * 0.60f, h * 0.78f)
                    lineTo(w * 0.30f, h * 0.78f)
                }
                drawPath(b, accentColor, style = stroke)
            }
        }
    }
}
