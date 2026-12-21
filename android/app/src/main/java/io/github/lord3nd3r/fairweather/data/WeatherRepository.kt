package io.github.lord3nd3r.fairweather.data

import io.github.lord3nd3r.fairweather.BuildConfig
import io.github.lord3nd3r.fairweather.model.*
import io.github.lord3nd3r.fairweather.util.WeatherUtils
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import okhttp3.HttpUrl.Companion.toHttpUrl
import okhttp3.OkHttpClient
import okhttp3.Request
import java.io.IOException
import java.util.Locale
import java.util.concurrent.TimeUnit

class WeatherRepository {

    private val client = OkHttpClient.Builder()
        .connectTimeout(12, TimeUnit.SECONDS)
        .readTimeout(15, TimeUnit.SECONDS)
        .writeTimeout(12, TimeUnit.SECONDS)
        .build()

    private val userAgent = "Fairweather-Android/${BuildConfig.VERSION_NAME} (https://github.com/lord3nd3r/fairweather)"

    private suspend fun getString(url: String, extraHeaders: Map<String, String> = emptyMap()): String =
        withContext(Dispatchers.IO) {
            val reqBuilder = Request.Builder()
                .url(url)
                .header("User-Agent", userAgent)
                .header("Accept", "application/json")
            extraHeaders.forEach { (k, v) -> reqBuilder.header(k, v) }

            client.newCall(reqBuilder.build()).execute().use { resp ->
                if (!resp.isSuccessful) {
                    throw IOException("HTTP ${resp.code} from ${resp.request.url.host}")
                }
                val body = resp.body?.string() ?: throw IOException("Empty response body")
                if (body.length > 5 * 1024 * 1024) {
                    throw IOException("Response exceeds 5 MB limit")
                }
                body
            }
        }

    suspend fun searchLocations(query: String): List<SavedLocation> {
        val trimmed = query.trim()
        if (trimmed.length < 2) return emptyList()
        val url = "https://geocoding-api.open-meteo.com/v1/search".toHttpUrl().newBuilder()
            .addQueryParameter("name", trimmed)
            .addQueryParameter("count", "10")
            .addQueryParameter("language", "en")
            .addQueryParameter("format", "json")
            .build()
            .toString()
        return WeatherParsers.parseGeocodingResponse(getString(url))
    }

    suspend fun fetchForecast(location: SavedLocation): WeatherSnapshot {
        val url = "https://api.open-meteo.com/v1/forecast".toHttpUrl().newBuilder()
            .addQueryParameter("latitude", String.format(Locale.US, "%.4f", location.latitude))
            .addQueryParameter("longitude", String.format(Locale.US, "%.4f", location.longitude))
            .addQueryParameter(
                "current",
                "temperature_2m,relative_humidity_2m,apparent_temperature,is_day,precipitation," +
                    "weather_code,cloud_cover,pressure_msl,wind_speed_10m,wind_direction_10m,wind_gusts_10m"
            )
            .addQueryParameter(
                "hourly",
                "temperature_2m,apparent_temperature,precipitation_probability,precipitation," +
                    "weather_code,wind_speed_10m,uv_index,visibility,is_day"
            )
            .addQueryParameter(
                "daily",
                "weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset," +
                    "uv_index_max,precipitation_sum,precipitation_probability_max,wind_speed_10m_max"
            )
            .addQueryParameter("timezone", "auto")
            .addQueryParameter("forecast_days", "7")
            .build()
            .toString()
        return WeatherParsers.parseForecastResponse(getString(url), location)
    }

    suspend fun fetchAlerts(location: SavedLocation): List<WeatherAlert> {
        val provider = WeatherUtils.alertProviderForCountry(location.countryCode, location.country)
        return try {
            when (provider) {
                AlertProvider.NWS -> {
                    val lat = String.format(Locale.US, "%.4f", location.latitude)
                    val lon = String.format(Locale.US, "%.4f", location.longitude)
                    val url = "https://api.weather.gov/alerts/active?point=$lat,$lon"
                    WeatherParsers.parseNwsAlerts(
                        getString(url, mapOf("Accept" to "application/geo+json"))
                    )
                }
                AlertProvider.ECCC -> {
                    val lat = location.latitude
                    val lon = location.longitude
                    val delta = 0.35
                    val bbox = String.format(
                        Locale.US,
                        "%.4f,%.4f,%.4f,%.4f",
                        lon - delta, lat - delta, lon + delta, lat + delta
                    )
                    val url = "https://api.weather.gc.ca/collections/weather-alerts/items".toHttpUrl()
                        .newBuilder()
                        .addQueryParameter("bbox", bbox)
                        .addQueryParameter("f", "json")
                        .addQueryParameter("limit", "20")
                        .build()
                        .toString()
                    WeatherParsers.parseEcccAlerts(getString(url))
                }
                AlertProvider.DWD -> {
                    val lat = location.latitude
                    val lon = location.longitude
                    val delta = 0.35
                    val bbox = String.format(
                        Locale.US,
                        "%.4f,%.4f,%.4f,%.4f,EPSG:4326",
                        lat - delta, lon - delta, lat + delta, lon + delta
                    )
                    val url = "https://maps.dwd.de/geoserver/wfs".toHttpUrl().newBuilder()
                        .addQueryParameter("service", "WFS")
                        .addQueryParameter("version", "2.0.0")
                        .addQueryParameter("request", "GetFeature")
                        .addQueryParameter("typeNames", "dwd:Warnungen_Gemeinden")
                        .addQueryParameter("outputFormat", "application/json")
                        .addQueryParameter("bbox", bbox)
                        .addQueryParameter("count", "20")
                        .build()
                        .toString()
                    WeatherParsers.parseDwdAlerts(getString(url))
                }
                AlertProvider.NONE -> emptyList()
            }
        } catch (_: Exception) {
            emptyList()
        }
    }

    suspend fun fetchAirQuality(location: SavedLocation): AirQuality {
        val url = "https://air-quality-api.open-meteo.com/v1/air-quality".toHttpUrl().newBuilder()
            .addQueryParameter("latitude", String.format(Locale.US, "%.4f", location.latitude))
            .addQueryParameter("longitude", String.format(Locale.US, "%.4f", location.longitude))
            .addQueryParameter(
                "current",
                "us_aqi,european_aqi,pm10,pm2_5,ozone,nitrogen_dioxide,uv_index"
            )
            .build()
            .toString()
        return WeatherParsers.parseAirQualityResponse(getString(url))
    }

    suspend fun fetchMarine(location: SavedLocation): MarineConditions {
        val url = "https://marine-api.open-meteo.com/v1/marine".toHttpUrl().newBuilder()
            .addQueryParameter("latitude", String.format(Locale.US, "%.4f", location.latitude))
            .addQueryParameter("longitude", String.format(Locale.US, "%.4f", location.longitude))
            .addQueryParameter(
                "current",
                "wave_height,wave_direction,wave_period,swell_wave_height,swell_wave_direction,swell_wave_period"
            )
            .build()
            .toString()
        return try {
            WeatherParsers.parseMarineResponse(getString(url))
        } catch (_: Exception) {
            MarineConditions(valid = true, available = false)
        }
    }

    suspend fun fetchSpaceWeather(): SpaceWeatherSummary {
        val url = "https://services.swpc.noaa.gov/products/noaa-planetary-k-index.json"
        return WeatherParsers.parseSwpcKpIndex(getString(url))
    }

    suspend fun fetchMarsWeather(nasaApiKey: String): MarsWeatherSummary {
        val key = nasaApiKey.trim().ifBlank { "DEMO_KEY" }
        val url = "https://api.nasa.gov/insight_weather/".toHttpUrl().newBuilder()
            .addQueryParameter("api_key", key)
            .addQueryParameter("feedtype", "json")
            .addQueryParameter("ver", "1.0")
            .build()
            .toString()
        return try {
            WeatherParsers.parseMarsWeatherResponse(getString(url))
        } catch (e: Exception) {
            MarsWeatherSummary(
                valid = false,
                statusMessage = if (nasaApiKey.isBlank()) {
                    "Add an optional NASA API key in Settings if DEMO_KEY is rate-limited."
                } else {
                    "Mars telemetry unavailable: ${e.message}"
                }
            )
        }
    }

    suspend fun checkForUpdates(): UpdateCheckResult {
        val url = "https://api.github.com/repos/lord3nd3r/fairweather/releases/latest"
        return WeatherParsers.parseGitHubRelease(
            getString(url, mapOf("Accept" to "application/vnd.github+json")),
            BuildConfig.VERSION_NAME
        )
    }
}
