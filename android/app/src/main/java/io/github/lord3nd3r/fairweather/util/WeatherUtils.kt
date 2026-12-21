package io.github.lord3nd3r.fairweather.util

import io.github.lord3nd3r.fairweather.model.*
import java.time.Instant
import java.time.LocalDate
import java.time.LocalDateTime
import java.time.ZoneOffset
import java.time.format.DateTimeFormatter
import java.util.Locale
import kotlin.math.*

object WeatherUtils {

    fun weatherCodeDescription(wmoCode: Int): String = when (wmoCode) {
        0 -> "Clear sky"
        1 -> "Mainly clear"
        2 -> "Partly cloudy"
        3 -> "Overcast"
        45 -> "Fog"
        48 -> "Depositing rime fog"
        51 -> "Light drizzle"
        53 -> "Moderate drizzle"
        55 -> "Dense drizzle"
        56 -> "Light freezing drizzle"
        57 -> "Dense freezing drizzle"
        61 -> "Slight rain"
        63 -> "Moderate rain"
        65 -> "Heavy rain"
        66 -> "Light freezing rain"
        67 -> "Heavy freezing rain"
        71 -> "Slight snowfall"
        73 -> "Moderate snowfall"
        75 -> "Heavy snowfall"
        77 -> "Snow grains"
        80 -> "Slight rain showers"
        81 -> "Moderate rain showers"
        82 -> "Violent rain showers"
        85 -> "Slight snow showers"
        86 -> "Heavy snow showers"
        95 -> "Thunderstorm"
        96 -> "Thunderstorm with slight hail"
        99 -> "Thunderstorm with heavy hail"
        else -> "Unknown conditions"
    }

    fun weatherCodeCategory(wmoCode: Int): WeatherCategory = when (wmoCode) {
        0, 1 -> WeatherCategory.Clear
        2 -> WeatherCategory.PartlyCloudy
        3 -> WeatherCategory.Overcast
        45, 48 -> WeatherCategory.Fog
        51, 53, 55 -> WeatherCategory.Drizzle
        56, 57, 66, 67 -> WeatherCategory.FreezingRain
        61, 63, 65 -> WeatherCategory.Rain
        71, 73, 75, 77, 85, 86 -> WeatherCategory.Snow
        80, 81, 82 -> WeatherCategory.Showers
        95, 96, 99 -> WeatherCategory.Thunderstorm
        else -> WeatherCategory.Unknown
    }

    fun compassDirection(degrees: Int): String {
        val dirs = arrayOf(
            "N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
            "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"
        )
        val normalized = ((degrees % 360) + 360) % 360
        val idx = floor((normalized + 11.25) / 22.5).toInt() % 16
        return dirs[idx]
    }

    fun celsiusToFahrenheit(c: Double): Double = c * 9.0 / 5.0 + 32.0
    fun kmhToMph(kmh: Double): Double = kmh * 0.6213711922
    fun kmhToKnots(kmh: Double): Double = kmh * 0.5399568035
    fun hpaToInHg(hpa: Double): Double = hpa * 0.0295299831
    fun mmToInches(mm: Double): Double = mm / 25.4
    fun metersToFeet(m: Double): Double = m * 3.28084

    fun calculateDewPointC(tempC: Double, humidityPercent: Int): Double {
        val rh = humidityPercent.toDouble().coerceIn(1.0, 100.0)
        val a = 17.625
        val b = 243.04
        val gamma = ln(rh / 100.0) + (a * tempC) / (b + tempC)
        return (b * gamma) / (a - gamma)
    }

    fun formatTemp(tempC: Double, unit: TempUnit, includeSymbol: Boolean = true): String {
        val v = if (unit == TempUnit.FAHRENHEIT) celsiusToFahrenheit(tempC) else tempC
        val rounded = v.roundToInt()
        return if (includeSymbol) "$rounded${unit.symbol}" else "$rounded°"
    }

    fun formatTempValue(tempC: Double, unit: TempUnit): Double =
        if (unit == TempUnit.FAHRENHEIT) celsiusToFahrenheit(tempC) else tempC

    fun formatWind(kmh: Double, directionDeg: Int, unit: WindUnit): String {
        val speed = formatWindSpeed(kmh, unit)
        return "$speed ${compassDirection(directionDeg)}"
    }

    fun formatWindSpeed(kmh: Double, unit: WindUnit): String {
        val v = when (unit) {
            WindUnit.MPH -> kmhToMph(kmh)
            WindUnit.KMH -> kmh
            WindUnit.KNOTS -> kmhToKnots(kmh)
        }
        return "${v.roundToInt()} ${unit.symbol}"
    }

    fun formatPressure(hpa: Double, unit: PressureUnit): String = when (unit) {
        PressureUnit.INHG -> String.format(Locale.US, "%.2f inHg", hpaToInHg(hpa))
        PressureUnit.HPA -> String.format(Locale.US, "%.0f hPa", hpa)
    }

    fun formatVisibility(meters: Double, tempUnit: TempUnit): String =
        if (tempUnit == TempUnit.FAHRENHEIT) {
            val miles = meters / 1609.344
            if (miles >= 10.0) "${miles.roundToInt()} mi" else String.format(Locale.US, "%.1f mi", miles)
        } else {
            val km = meters / 1000.0
            if (km >= 10.0) "${km.roundToInt()} km" else String.format(Locale.US, "%.1f km", km)
        }

    fun formatPrecip(mm: Double, tempUnit: TempUnit): String =
        if (tempUnit == TempUnit.FAHRENHEIT) {
            String.format(Locale.US, "%.2f in", mmToInches(mm))
        } else {
            String.format(Locale.US, "%.1f mm", mm)
        }

    fun formatWaveHeight(meters: Double, tempUnit: TempUnit): String =
        if (tempUnit == TempUnit.FAHRENHEIT) {
            String.format(Locale.US, "%.1f ft", metersToFeet(meters))
        } else {
            String.format(Locale.US, "%.1f m", meters)
        }

    fun usAqiCategory(aqi: Double): String = when {
        aqi <= 50.0 -> "Good"
        aqi <= 100.0 -> "Moderate"
        aqi <= 150.0 -> "Sensitive Groups"
        aqi <= 200.0 -> "Unhealthy"
        aqi <= 300.0 -> "Very Unhealthy"
        else -> "Hazardous"
    }

    fun uvIndexCategory(uv: Double): String = when {
        uv < 3.0 -> "Low"
        uv < 6.0 -> "Moderate"
        uv < 8.0 -> "High"
        uv < 11.0 -> "Very High"
        else -> "Extreme"
    }

    fun geomagneticScaleForKp(kp: Double): String = when {
        kp >= 9.0 -> "G5 Extreme Storm"
        kp >= 8.0 -> "G4 Severe Storm"
        kp >= 7.0 -> "G3 Strong Storm"
        kp >= 6.0 -> "G2 Moderate Storm"
        kp >= 5.0 -> "G1 Minor Storm"
        kp >= 4.0 -> "Active (G0)"
        kp >= 3.0 -> "Unsettled (G0)"
        else -> "Quiet (G0)"
    }

    fun alertProviderForCountry(countryCode: String, country: String): AlertProvider {
        val code = countryCode.trim().uppercase(Locale.US)
        return when {
            code == "US" || country.equals("United States", ignoreCase = true) -> AlertProvider.NWS
            code == "CA" || country.equals("Canada", ignoreCase = true) -> AlertProvider.ECCC
            code == "DE" || country.equals("Germany", ignoreCase = true) -> AlertProvider.DWD
            else -> AlertProvider.NONE
        }
    }

    fun calculateMoonInfo(utcInstant: Instant = Instant.now()): MoonInfo {
        val epochSeconds = LocalDateTime.of(2000, 1, 6, 18, 14, 0)
            .toEpochSecond(ZoneOffset.UTC)
        val synodicMonth = 29.530588853
        val daysSinceEpoch = (utcInstant.epochSecond - epochSeconds) / 86400.0
        var age = daysSinceEpoch % synodicMonth
        if (age < 0.0) age += synodicMonth

        val phase = age / synodicMonth
        val illumination = ((1.0 - cos(2.0 * PI * phase)) * 50.0).coerceIn(0.0, 100.0)

        val phaseName = when {
            phase < 0.03 || phase >= 0.97 -> "New Moon"
            phase < 0.22 -> "Waxing Crescent"
            phase < 0.28 -> "First Quarter"
            phase < 0.47 -> "Waxing Gibbous"
            phase < 0.53 -> "Full Moon"
            phase < 0.72 -> "Waning Gibbous"
            phase < 0.78 -> "Last Quarter"
            else -> "Waning Crescent"
        }

        val fullAge = synodicMonth / 2.0
        val daysToFull = if (age <= fullAge) {
            (fullAge - age).roundToInt()
        } else {
            (synodicMonth - age + fullAge).roundToInt()
        }
        val daysToNew = (synodicMonth - age).roundToInt()

        return MoonInfo(
            phaseFraction = phase,
            ageDays = age,
            illuminationPercent = illumination,
            phaseName = phaseName,
            daysToFullMoon = daysToFull,
            daysToNewMoon = daysToNew
        )
    }

    fun calculateDaylightInfo(
        sunriseIso: String,
        sunsetIso: String,
        currentLocalIso: String
    ): DaylightInfo? {
        return try {
            val sr = LocalDateTime.parse(sunriseIso)
            val ss = LocalDateTime.parse(sunsetIso)
            val now = if (currentLocalIso.isNotBlank()) LocalDateTime.parse(currentLocalIso) else LocalDateTime.now()
            val timeFmt = DateTimeFormatter.ofPattern("h:mm a", Locale.US)

            val srMin = sr.hour * 60 + sr.minute
            val ssMin = ss.hour * 60 + ss.minute
            val nowMin = now.hour * 60 + now.minute
            val totalDayMin = (ssMin - srMin).coerceAtLeast(1)

            val progress = ((nowMin - srMin).toFloat() / totalDayMin.toFloat()).coerceIn(0f, 1f)
            val isDaylight = nowMin in srMin..ssMin

            val dayH = totalDayMin / 60
            val dayM = totalDayMin % 60
            val statusText = when {
                nowMin < srMin -> {
                    val diff = srMin - nowMin
                    "Sunrise in ${diff / 60}h ${diff % 60}m"
                }
                nowMin <= ssMin -> {
                    val diff = ssMin - nowMin
                    "${diff / 60}h ${diff % 60}m of daylight left"
                }
                else -> "Sun has set"
            }

            DaylightInfo(
                sunriseLabel = sr.format(timeFmt),
                sunsetLabel = ss.format(timeFmt),
                progress = progress,
                isDaylight = isDaylight,
                statusText = statusText,
                dayLengthText = "${dayH}h ${dayM}m daylight"
            )
        } catch (_: Exception) {
            null
        }
    }

    fun formatHourLabel(isoTime: String): String = try {
        val dt = LocalDateTime.parse(isoTime)
        dt.format(DateTimeFormatter.ofPattern("ha", Locale.US)).lowercase(Locale.US)
    } catch (_: Exception) {
        isoTime.takeLast(5)
    }

    fun formatDayName(isoDate: String, index: Int): String {
        if (index == 0) return "Today"
        return try {
            val d = LocalDate.parse(isoDate)
            d.format(DateTimeFormatter.ofPattern("EEE", Locale.US))
        } catch (_: Exception) {
            isoDate
        }
    }

    fun formatShortDate(isoDate: String): String = try {
        val d = LocalDate.parse(isoDate)
        d.format(DateTimeFormatter.ofPattern("MMM d", Locale.US))
    } catch (_: Exception) {
        isoDate
    }

    private enum class SnarkBucket {
        Alert, Thunderstorm, HeavyRain, Drizzle, Snow, Freezing, Heat, Muggy, Windy,
        Fog, Gloomy, ClearNight, Pleasant, NoData
    }

    private fun snarkBucketFor(c: CurrentConditions, hasAlert: Boolean): SnarkBucket {
        if (!c.valid) return SnarkBucket.NoData
        if (hasAlert) return SnarkBucket.Alert
        val cat = weatherCodeCategory(c.weatherCode)
        when (cat) {
            WeatherCategory.Thunderstorm -> return SnarkBucket.Thunderstorm
            WeatherCategory.Snow -> return SnarkBucket.Snow
            WeatherCategory.FreezingRain -> return SnarkBucket.Freezing
            WeatherCategory.Rain, WeatherCategory.Showers -> return SnarkBucket.HeavyRain
            WeatherCategory.Drizzle -> return SnarkBucket.Drizzle
            else -> Unit
        }
        if (c.temperatureC <= -10.0) return SnarkBucket.Snow
        if (c.temperatureC >= 32.0) return SnarkBucket.Heat
        if (c.temperatureC >= 24.0 && c.humidityPercent >= 75) return SnarkBucket.Muggy
        if (c.windSpeedKmh >= 40.0 || c.windGustsKmh >= 60.0) return SnarkBucket.Windy
        if (cat == WeatherCategory.Fog) return SnarkBucket.Fog
        if (cat == WeatherCategory.Overcast) return SnarkBucket.Gloomy
        if (!c.isDay && (cat == WeatherCategory.Clear || cat == WeatherCategory.PartlyCloudy)) {
            return SnarkBucket.ClearNight
        }
        return SnarkBucket.Pleasant
    }

    private fun snarkLines(bucket: SnarkBucket): List<String> = when (bucket) {
        SnarkBucket.Alert -> listOf(
            "The weather service issued an alert, which is its polite way of saying \"maybe stay inside, genius.\"",
            "There's an active weather alert. No, checking it again won't make it nicer. Go read it.",
            "Somewhere a meteorologist is waving a red flag at you specifically. Tap the alert banner for details.",
            "Active alert in effect. Your umbrella has filed for early retirement.",
            "The sky has officially filed a complaint. Read the alert before you argue with it."
        )
        SnarkBucket.Thunderstorm -> listOf(
            "Thunderstorms. The sky is doing its best impression of a rock concert you didn't buy tickets for.",
            "Lightning, thunder, drama. Honestly, the clouds are showing off.",
            "It's storming. Yes, the dog already knows. Yes, the dog is under the couch.",
            "Nature is bowling upstairs again. Try not to be the pin.",
            "Thunderstorms today. Great day to discover you own board games."
        )
        SnarkBucket.HeavyRain -> listOf(
            "It's raining hard enough that ducks are filing noise complaints.",
            "Rain. Lots of it. Your shoes have officially become boats.",
            "The sky is emptying its pockets all over your plans.",
            "Heavy rain today. Somewhere, a gutter is having the best day of its life.",
            "Bring an umbrella, a raincoat, and a backup umbrella. Then bring a towel."
        )
        SnarkBucket.Drizzle -> listOf(
            "Drizzle: rain that can't commit. Much like your plans for the weekend.",
            "It's not raining, it's just aggressively misting at you.",
            "Drizzle today. Just enough to ruin your hair, not enough to justify an umbrella.",
            "The sky is spitting. Rude."
        )
        SnarkBucket.Snow -> listOf(
            "Snow. Congratulations, you're living inside a snow globe, and someone keeps shaking it.",
            "It's snowing. Your driveway has already started writing its resignation letter.",
            "Snow today. Hope you like scraping, shoveling, and questioning your life choices.",
            "Winter called. It wants its dramatic entrance back.",
            "Bundle up. The snowflakes are cute; the wind chill is not."
        )
        SnarkBucket.Freezing -> listOf(
            "Freezing rain: all the misery of rain, plus a complimentary ice rink on every surface.",
            "It's icy out there. Sidewalks have become slip-and-slides nobody asked for.",
            "Freezing conditions. Walk like a penguin and pretend it's a lifestyle choice.",
            "Ice everywhere. Your car is currently a popsicle with delusions of transportation."
        )
        SnarkBucket.Heat -> listOf(
            "It's scorching. The sun has clearly decided this is personal.",
            "Hot enough to fry an egg on the sidewalk, and the sidewalk knows it.",
            "Scorching heat today. Your air conditioner deserves a raise.",
            "The forecast is basically \"surface of a frying pan.\" Hydrate, hero.",
            "It's so hot the shade is sweating."
        )
        SnarkBucket.Muggy -> listOf(
            "Warm and muggy. The air isn't air anymore, it's soup.",
            "Humidity this high should come with a swimming instructor.",
            "It's muggy. You stepped outside and immediately became a damp towel.",
            "The atmosphere is 90% water and 10% regret. Enjoy your sauna."
        )
        SnarkBucket.Windy -> listOf(
            "It's windy. Your hair had plans today. The wind had other plans.",
            "Hold onto your hat, your papers, and your dignity.",
            "Windy conditions. Somewhere a trampoline is touring the neighborhood.",
            "The wind is out here rearranging everyone's patio furniture for free.",
            "Breezy? No. This is the atmosphere doing cardio."
        )
        SnarkBucket.Fog -> listOf(
            "Foggy. Visibility is roughly \"the end of your own nose.\"",
            "The fog rolled in and took the scenery with it.",
            "It's foggy out. Somewhere a horror movie director is thrilled.",
            "Fog today. Drive slowly, the road is playing hide-and-seek."
        )
        SnarkBucket.Gloomy -> listOf(
            "Overcast and gloomy. The sky put on its gray sweatpants and gave up.",
            "Clouds everywhere, sun nowhere. Classic.",
            "Gray skies today, matching the mood of everyone who wanted sunshine.",
            "The sun called in sick. The clouds are covering its shift."
        )
        SnarkBucket.ClearNight -> listOf(
            "Clear night. The stars are out, showing off as usual.",
            "Clear skies tonight. Perfect for stargazing, or pretending you'll finally go to bed early.",
            "A clear night. Even the moon is judging your sleep schedule.",
            "Nice clear night. Go outside, look up, and remember you're tiny."
        )
        SnarkBucket.Pleasant -> listOf(
            "Pleasant weather. Enjoy it, because it won't last and you know it.",
            "Nice out. Go outside before the weather changes its mind.",
            "Clear and mild. Even I can't find anything to complain about. Annoying.",
            "Beautiful day. Yes, really. Don't get used to it.",
            "The weather is behaving itself today. Suspicious, but enjoy it."
        )
        SnarkBucket.NoData -> listOf(
            "No weather data yet. Even the forecast is ignoring you.",
            "Still waiting on the weather. Patience, drama queen."
        )
    }

    fun snarkyCommentary(current: CurrentConditions, hasAlert: Boolean, variantIndex: Int): String {
        val lines = snarkLines(snarkBucketFor(current, hasAlert))
        if (lines.isEmpty()) return ""
        val idx = ((variantIndex % lines.size) + lines.size) % lines.size
        return lines[idx]
    }

    fun isNewerVersion(latestTag: String, currentVersion: String): Boolean {
        val latest = parseSemver(latestTag)
        val current = parseSemver(currentVersion)
        for (i in 0 until 3) {
            if (latest[i] > current[i]) return true
            if (latest[i] < current[i]) return false
        }
        return false
    }

    private fun parseSemver(version: String): IntArray {
        val cleaned = version.trim().removePrefix("v").removePrefix("V").split("-", "+")[0]
        val parts = cleaned.split(".")
        return intArrayOf(
            parts.getOrNull(0)?.toIntOrNull() ?: 0,
            parts.getOrNull(1)?.toIntOrNull() ?: 0,
            parts.getOrNull(2)?.toIntOrNull() ?: 0
        )
    }
}
