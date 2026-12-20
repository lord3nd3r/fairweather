#include "weather_icons.h"
#include "weather_utils.h"

#include <QFont>
#include <QFontDatabase>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QtMath>
#include <cmath>

namespace fw {

namespace {

void drawSun(QPainter& p, QPointF center, qreal radius) {
    // Rays
    QPen rayPen(QColor(255, 196, 38), radius * 0.16, Qt::SolidLine, Qt::RoundCap);
    p.setPen(rayPen);
    for (int i = 0; i < 8; ++i) {
        qreal angle = i * M_PI / 4.0;
        QPointF p1(center.x() + std::cos(angle) * radius * 1.28,
                   center.y() + std::sin(angle) * radius * 1.28);
        QPointF p2(center.x() + std::cos(angle) * radius * 1.62,
                   center.y() + std::sin(angle) * radius * 1.62);
        p.drawLine(p1, p2);
    }

    QRadialGradient grad(center - QPointF(radius * 0.25, radius * 0.25), radius * 1.25);
    grad.setColorAt(0.0, QColor(255, 240, 128));
    grad.setColorAt(0.7, QColor(255, 189, 36));
    grad.setColorAt(1.0, QColor(242, 138, 12));
    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawEllipse(center, radius, radius);
}

void drawCrescentMoon(QPainter& p, QPointF center, qreal radius) {
    QPainterPath outer;
    outer.addEllipse(center, radius, radius);
    QPainterPath cutout;
    cutout.addEllipse(center + QPointF(radius * 0.42, -radius * 0.18), radius * 0.85, radius * 0.85);
    QPainterPath crescent = outer.subtracted(cutout);

    QLinearGradient grad(center - QPointF(radius, radius), center + QPointF(radius, radius));
    grad.setColorAt(0.0, QColor(245, 243, 210));
    grad.setColorAt(1.0, QColor(208, 206, 165));
    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawPath(crescent);
}

void drawCloud(QPainter& p, QRectF rect, const QColor& topColor, const QColor& bottomColor) {
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    qreal x = rect.x();
    qreal y = rect.y();
    qreal w = rect.width();
    qreal h = rect.height();

    path.addRoundedRect(QRectF(x + w * 0.08, y + h * 0.45, w * 0.84, h * 0.48), h * 0.24, h * 0.24);
    path.addEllipse(QRectF(x + w * 0.16, y + h * 0.18, w * 0.36, h * 0.56));
    path.addEllipse(QRectF(x + w * 0.38, y + h * 0.05, w * 0.38, h * 0.64));
    path.addEllipse(QRectF(x + w * 0.60, y + h * 0.28, w * 0.28, h * 0.48));
    path = path.simplified();

    QLinearGradient grad(rect.topLeft(), rect.bottomLeft());
    grad.setColorAt(0.0, topColor);
    grad.setColorAt(1.0, bottomColor);
    p.setPen(QPen(bottomColor.darker(115), qMax<qreal>(1.0, w * 0.02)));
    p.setBrush(grad);
    p.drawPath(path);
}

void drawRainDrops(QPainter& p, qreal size, int count, const QColor& color) {
    QPen pen(color, qMax<qreal>(1.8, size * 0.045), Qt::SolidLine, Qt::RoundCap);
    p.setPen(pen);
    qreal startX = size * 0.26;
    qreal step = (size * 0.48) / qMax(1, count - 1);
    for (int i = 0; i < count; ++i) {
        qreal x = startX + i * step;
        qreal y1 = size * 0.72 + (i % 2) * size * 0.05;
        qreal y2 = y1 + size * 0.14;
        p.drawLine(QPointF(x, y1), QPointF(x - size * 0.05, y2));
    }
}

void drawSnowflakes(QPainter& p, qreal size) {
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(225, 242, 255));
    const QPointF pts[] = {
        {size * 0.30, size * 0.77},
        {size * 0.50, size * 0.82},
        {size * 0.70, size * 0.76},
        {size * 0.40, size * 0.88},
        {size * 0.60, size * 0.87}
    };
    qreal r = qMax<qreal>(2.0, size * 0.042);
    for (const auto& pt : pts) {
        p.drawEllipse(pt, r, r);
    }
}

void drawLightning(QPainter& p, qreal size) {
    QPainterPath bolt;
    bolt.moveTo(size * 0.53, size * 0.62);
    bolt.lineTo(size * 0.42, size * 0.79);
    bolt.lineTo(size * 0.51, size * 0.79);
    bolt.lineTo(size * 0.45, size * 0.94);
    bolt.lineTo(size * 0.62, size * 0.74);
    bolt.lineTo(size * 0.52, size * 0.74);
    bolt.closeSubpath();

    p.setPen(QPen(QColor(210, 130, 0), qMax<qreal>(1.0, size * 0.015)));
    p.setBrush(QColor(255, 218, 56));
    p.drawPath(bolt);
}

} // namespace

QPixmap renderWeatherPixmap(WeatherCategory category, bool isDay, int size) {
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    const qreal s = static_cast<qreal>(size);

    switch (category) {
        case WeatherCategory::Clear:
            if (isDay) {
                drawSun(p, QPointF(s * 0.50, s * 0.50), s * 0.23);
            } else {
                drawCrescentMoon(p, QPointF(s * 0.52, s * 0.50), s * 0.28);
            }
            break;

        case WeatherCategory::PartlyCloudy:
            if (isDay) {
                drawSun(p, QPointF(s * 0.35, s * 0.34), s * 0.16);
            } else {
                drawCrescentMoon(p, QPointF(s * 0.34, s * 0.32), s * 0.19);
            }
            drawCloud(p, QRectF(s * 0.18, s * 0.32, s * 0.72, s * 0.48),
                      QColor(246, 250, 255), QColor(200, 214, 230));
            break;

        case WeatherCategory::Overcast:
            drawCloud(p, QRectF(s * 0.18, s * 0.18, s * 0.68, s * 0.44),
                      QColor(212, 222, 234), QColor(168, 182, 198));
            drawCloud(p, QRectF(s * 0.10, s * 0.32, s * 0.78, s * 0.48),
                      QColor(236, 242, 248), QColor(186, 200, 216));
            break;

        case WeatherCategory::Fog: {
            drawCloud(p, QRectF(s * 0.14, s * 0.18, s * 0.72, s * 0.44),
                      QColor(225, 233, 242), QColor(184, 196, 210));
            QPen fogPen(QColor(165, 180, 196), qMax<qreal>(2.0, s * 0.05), Qt::SolidLine, Qt::RoundCap);
            p.setPen(fogPen);
            p.drawLine(QPointF(s * 0.18, s * 0.68), QPointF(s * 0.82, s * 0.68));
            p.drawLine(QPointF(s * 0.24, s * 0.78), QPointF(s * 0.76, s * 0.78));
            p.drawLine(QPointF(s * 0.20, s * 0.88), QPointF(s * 0.70, s * 0.88));
            break;
        }

        case WeatherCategory::Drizzle:
            drawCloud(p, QRectF(s * 0.12, s * 0.18, s * 0.76, s * 0.48),
                      QColor(222, 232, 242), QColor(170, 186, 204));
            drawRainDrops(p, s, 3, QColor(95, 175, 245));
            break;

        case WeatherCategory::Rain:
        case WeatherCategory::Showers:
            drawCloud(p, QRectF(s * 0.12, s * 0.16, s * 0.76, s * 0.48),
                      QColor(198, 212, 228), QColor(138, 158, 182));
            drawRainDrops(p, s, 4, QColor(58, 145, 235));
            break;

        case WeatherCategory::FreezingRain:
            drawCloud(p, QRectF(s * 0.12, s * 0.16, s * 0.76, s * 0.48),
                      QColor(198, 218, 236), QColor(136, 166, 198));
            drawRainDrops(p, s, 3, QColor(86, 196, 245));
            drawSnowflakes(p, s);
            break;

        case WeatherCategory::Snow:
            drawCloud(p, QRectF(s * 0.12, s * 0.16, s * 0.76, s * 0.48),
                      QColor(228, 238, 248), QColor(176, 194, 214));
            drawSnowflakes(p, s);
            break;

        case WeatherCategory::Thunderstorm:
            drawCloud(p, QRectF(s * 0.12, s * 0.14, s * 0.76, s * 0.48),
                      QColor(148, 162, 180), QColor(94, 108, 126));
            drawLightning(p, s);
            drawRainDrops(p, s, 2, QColor(72, 156, 240));
            break;

        case WeatherCategory::Unknown:
        default:
            drawCloud(p, QRectF(s * 0.14, s * 0.24, s * 0.72, s * 0.50),
                      QColor(224, 232, 240), QColor(176, 190, 206));
            break;
    }

    return pm;
}

QPixmap renderMoonPixmap(double phaseFraction, int size) {
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    const qreal margin = size * 0.08;
    const QRectF disc(margin, margin, size - 2 * margin, size - 2 * margin);
    const qreal r = disc.width() / 2.0;
    const QPointF c = disc.center();

    // Dark side of the moon
    p.setPen(QPen(QColor(100, 112, 134), 1.5));
    p.setBrush(QColor(34, 42, 58));
    p.drawEllipse(disc);

    // Illuminated portion using two arcs / ellipse terminator
    double phase = std::fmod(phaseFraction, 1.0);
    if (phase < 0.0) phase += 1.0;

    if (phase > 0.02 && phase < 0.98) {
        QPainterPath clipPath;
        clipPath.addEllipse(disc);
        p.setClipPath(clipPath);

        const QColor litColor(246, 240, 205);
        const QColor darkColor(34, 42, 58);

        bool waxing = (phase < 0.5);
        // Base lit hemisphere
        p.setPen(Qt::NoPen);
        p.setBrush(litColor);
        if (waxing) {
            p.drawRect(QRectF(c.x(), disc.top(), r, disc.height()));
        } else {
            p.drawRect(QRectF(disc.left(), disc.top(), r, disc.height()));
        }

        // Terminator ellipse width = r * |cos(2*pi*phase)|
        double cosVal = std::cos(2.0 * M_PI * phase);
        qreal termHalfW = std::abs(cosVal) * r;
        QRectF termRect(c.x() - termHalfW, disc.top(), termHalfW * 2.0, disc.height());

        // For crescent (cosVal > 0), dark covers part of the lit half; for gibbous (cosVal < 0), lit extends into dark half
        if (cosVal > 0.0) {
            p.setBrush(darkColor);
        } else {
            p.setBrush(litColor);
        }
        p.drawEllipse(termRect);
    }

    return pm;
}

QIcon renderAppIcon(int size) {
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient bg(0, 0, size, size);
    bg.setColorAt(0.0, QColor(36, 128, 224));
    bg.setColorAt(1.0, QColor(20, 74, 156));
    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRoundedRect(QRectF(size * 0.05, size * 0.05, size * 0.90, size * 0.90), size * 0.22, size * 0.22);

    QPixmap weather = renderWeatherPixmap(WeatherCategory::PartlyCloudy, true, static_cast<int>(size * 0.80));
    p.drawPixmap(static_cast<int>(size * 0.10), static_cast<int>(size * 0.10), weather);

    return QIcon(pm);
}

QIcon renderTrayIcon(WeatherCategory category, bool isDay, double tempC, UnitSystem units, bool hasAlert) {
    constexpr int size = 64;
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Rounded background pill
    QColor bgColor = hasAlert ? QColor(196, 48, 38) : (isDay ? QColor(32, 114, 198) : QColor(36, 48, 76));
    p.setPen(QPen(QColor(255, 255, 255, 80), 2));
    p.setBrush(bgColor);
    p.drawRoundedRect(QRectF(2, 2, size - 4, size - 4), 12, 12);

    // Small weather icon at top-center
    QPixmap mini = renderWeatherPixmap(category, isDay, 34);
    p.drawPixmap(15, 2, mini);

    // Bold temperature text at bottom
    int val = qRound((units == UnitSystem::US) ? celsiusToFahrenheit(tempC) : tempC);
    QString tempText = QString("%1°").arg(val);

    QFont font = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    font.setBold(true);
    font.setPixelSize(22);
    p.setFont(font);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 34, size, 28), Qt::AlignCenter, tempText);

    return QIcon(pm);
}

} // namespace fw
