package io.github.lord3nd3r.fairweather.model

enum class TempUnit(val label: String, val symbol: String) {
    FAHRENHEIT("Fahrenheit (°F)", "°F"),
    CELSIUS("Celsius (°C)", "°C")
}

enum class WindUnit(val label: String, val symbol: String) {
    MPH("mph", "mph"),
    KMH("km/h", "km/h"),
    KNOTS("kt", "kt")
}

enum class PressureUnit(val label: String, val symbol: String) {
    INHG("inHg", "inHg"),
    HPA("hPa", "hPa")
}

enum class ThemeMode(val label: String) {
    SYSTEM("System"),
    DARK("Dark"),
    LIGHT("Light")
}

enum class WeatherCategory {
    Clear,
    PartlyCloudy,
    Overcast,
    Fog,
    Drizzle,
    Rain,
    FreezingRain,
    Snow,
    Showers,
    Thunderstorm,
    Unknown
}

enum class AlertProvider(val label: String) {
    NWS("NOAA / National Weather Service (US)"),
    ECCC("Environment and Climate Change Canada (CA)"),
    DWD("Deutscher Wetterdienst (DE)"),
    NONE("No regional alert provider")
}

data class SavedLocation(
    val id: String,
    val name: String,
    val admin1: String = "",
    val country: String = "",
    val countryCode: String = "",
    val timezone: String = "",
    val latitude: Double,
    val longitude: Double,
    val isCurrentGps: Boolean = false
) {
    fun displayName(): String {
        val parts = mutableListOf<String>()
        if (name.isNotBlank()) parts += name
        if (admin1.isNotBlank() && !admin1.equals(name, ignoreCase = true)) parts += admin1
        if (countryCode.isNotBlank() && !countryCode.equals("US", ignoreCase = true)) {
            parts += countryCode
        } else if (admin1.isBlank() && country.isNotBlank()) {
            parts += country
        }
        return parts.joinToString(", ")
    }

    fun shortName(): String = name.ifBlank { displayName() }

    companion object {
        val DEFAULT_SEATTLE = SavedLocation(
            id = "seattle-wa-us",
            name = "Seattle",
            admin1 = "Washington",
            country = "United States",
            countryCode = "US",
            timezone = "America/Los_Angeles",
            latitude = 47.6062,
            longitude = -122.3321
        )
    }
}

data class CurrentConditions(
    val valid: Boolean = false,
    val observedAtIso: String = "",
    val temperatureC: Double = 0.0,
    val apparentTempC: Double = 0.0,
    val humidityPercent: Int = 0,
    val precipitationMm: Double = 0.0,
    val weatherCode: Int = -1,
    val cloudCoverPercent: Int = 0,
    val pressureHpa: Double = 1013.25,
    val windSpeedKmh: Double = 0.0,
    val windDirectionDeg: Int = 0,
    val windGustsKmh: Double = 0.0,
    val uvIndex: Double = 0.0,
    val visibilityMeters: Double = 16000.0,
    val isDay: Boolean = true
)

data class HourlyForecast(
    val timeIso: String,
    val temperatureC: Double,
    val apparentTempC: Double,
    val precipProbability: Int,
    val precipitationMm: Double,
    val weatherCode: Int,
    val windSpeedKmh: Double,
    val isDay: Boolean
)

data class DailyForecast(
    val dateIso: String,
    val weatherCode: Int,
    val tempMaxC: Double,
    val tempMinC: Double,
    val sunriseIso: String,
    val sunsetIso: String,
    val uvIndexMax: Double,
    val precipSumMm: Double,
    val precipProbMax: Int,
    val windSpeedMaxKmh: Double
)

data class WeatherAlert(
    val id: String,
    val event: String,
    val severity: String,
    val urgency: String = "",
    val headline: String = "",
    val description: String = "",
    val instruction: String = "",
    val areaDesc: String = "",
    val senderName: String = "",
    val expiresIso: String = ""
)

data class AirQuality(
    val valid: Boolean = false,
    val usAqi: Double = 0.0,
    val europeanAqi: Double = 0.0,
    val pm25: Double = 0.0,
    val pm10: Double = 0.0,
    val ozone: Double = 0.0,
    val nitrogenDioxide: Double = 0.0,
    val uvIndex: Double = 0.0
)

data class MarineConditions(
    val valid: Boolean = false,
    val available: Boolean = false,
    val waveHeightM: Double = 0.0,
    val waveDirectionDeg: Int = 0,
    val wavePeriodSec: Double = 0.0,
    val swellHeightM: Double = 0.0,
    val swellDirectionDeg: Int = 0,
    val swellPeriodSec: Double = 0.0
)

data class KpReading(
    val timeTag: String,
    val kp: Double
)

data class SpaceWeatherSummary(
    val valid: Boolean = false,
    val kpIndex: Double = 0.0,
    val geomagneticScale: String = "Quiet (G0)",
    val observedAt: String = "",
    val history: List<KpReading> = emptyList()
)

data class MarsSolWeather(
    val sol: String,
    val season: String,
    val minTempC: Double?,
    val maxTempC: Double?,
    val avgTempC: Double?,
    val pressurePa: Double?,
    val windSpeedMs: Double?,
    val firstUtc: String = ""
)

data class MarsWeatherSummary(
    val valid: Boolean = false,
    val sols: List<MarsSolWeather> = emptyList(),
    val statusMessage: String = ""
)

data class MoonInfo(
    val phaseFraction: Double,
    val ageDays: Double,
    val illuminationPercent: Double,
    val phaseName: String,
    val daysToFullMoon: Int,
    val daysToNewMoon: Int
)

data class DaylightInfo(
    val sunriseLabel: String,
    val sunsetLabel: String,
    val progress: Float,
    val isDaylight: Boolean,
    val statusText: String,
    val dayLengthText: String
)

data class WeatherSnapshot(
    val location: SavedLocation,
    val current: CurrentConditions = CurrentConditions(),
    val hourly: List<HourlyForecast> = emptyList(),
    val daily: List<DailyForecast> = emptyList(),
    val alerts: List<WeatherAlert> = emptyList(),
    val airQuality: AirQuality = AirQuality(),
    val marine: MarineConditions = MarineConditions(),
    val fetchedAtMillis: Long = 0L,
    val errorMessage: String? = null
)

data class AppSettings(
    val tempUnit: TempUnit = TempUnit.FAHRENHEIT,
    val windUnit: WindUnit = WindUnit.MPH,
    val pressureUnit: PressureUnit = PressureUnit.INHG,
    val themeMode: ThemeMode = ThemeMode.DARK,
    val snarkyMode: Boolean = false,
    val nasaApiKey: String = ""
)

data class UpdateCheckResult(
    val latestVersion: String,
    val currentVersion: String,
    val isUpdateAvailable: Boolean,
    val releaseUrl: String,
    val apkDownloadUrl: String?,
    val releaseNotes: String = ""
)
