package io.github.lord3nd3r.fairweather.data

import io.github.lord3nd3r.fairweather.model.*
import io.github.lord3nd3r.fairweather.util.WeatherUtils
import org.json.JSONArray
import org.json.JSONObject
import java.util.Locale

object WeatherParsers {

    fun parseGeocodingResponse(json: String): List<SavedLocation> {
        val root = JSONObject(json)
        val results = root.optJSONArray("results") ?: return emptyList()
        val out = mutableListOf<SavedLocation>()
        for (i in 0 until results.length()) {
            val obj = results.optJSONObject(i) ?: continue
            val name = obj.optString("name", "").trim()
            val lat = obj.optDouble("latitude", Double.NaN)
            val lon = obj.optDouble("longitude", Double.NaN)
            if (name.isBlank() || lat !in -90.0..90.0 || lon !in -180.0..180.0) continue
            val admin1 = obj.optString("admin1", "").trim()
            val country = obj.optString("country", "").trim()
            val countryCode = obj.optString("country_code", "").trim().uppercase(Locale.US)
            val timezone = obj.optString("timezone", "").trim()
            val id = obj.optLong("id", 0L).let {
                if (it != 0L) "om-$it" else "${name.lowercase(Locale.US)}-${lat}-${lon}"
            }
            out += SavedLocation(
                id = id,
                name = name,
                admin1 = admin1,
                country = country,
                countryCode = countryCode,
                timezone = timezone,
                latitude = lat,
                longitude = lon
            )
        }
        return out
    }

    fun parseForecastResponse(json: String, location: SavedLocation): WeatherSnapshot {
        val root = JSONObject(json)
        val curObj = root.optJSONObject("current")
        require(curObj != null && curObj.optDouble("temperature_2m", Double.NaN).isFinite()) {
            "Current temperature unavailable"
        }
        val hourlyObj = root.optJSONObject("hourly")
        val dailyObj = root.optJSONObject("daily")

        val hourlyList = mutableListOf<HourlyForecast>()
        if (hourlyObj != null) {
            val times = hourlyObj.optJSONArray("time")
            val temps = hourlyObj.optJSONArray("temperature_2m")
            val feels = hourlyObj.optJSONArray("apparent_temperature")
            val probs = hourlyObj.optJSONArray("precipitation_probability")
            val precips = hourlyObj.optJSONArray("precipitation")
            val codes = hourlyObj.optJSONArray("weather_code")
            val winds = hourlyObj.optJSONArray("wind_speed_10m")
            val isDays = hourlyObj.optJSONArray("is_day")
            val count = times?.length() ?: 0
            for (i in 0 until count) {
                hourlyList += HourlyForecast(
                    timeIso = times!!.optString(i, ""),
                    temperatureC = temps?.optDouble(i, 0.0) ?: 0.0,
                    apparentTempC = feels?.optDouble(i, 0.0) ?: 0.0,
                    precipProbability = probs?.optInt(i, 0) ?: 0,
                    precipitationMm = precips?.optDouble(i, 0.0) ?: 0.0,
                    weatherCode = codes?.optInt(i, -1) ?: -1,
                    windSpeedKmh = winds?.optDouble(i, 0.0) ?: 0.0,
                    isDay = (isDays?.optInt(i, 1) ?: 1) == 1
                )
            }
        }

        val dailyList = mutableListOf<DailyForecast>()
        if (dailyObj != null) {
            val dates = dailyObj.optJSONArray("time")
            val codes = dailyObj.optJSONArray("weather_code")
            val maxs = dailyObj.optJSONArray("temperature_2m_max")
            val mins = dailyObj.optJSONArray("temperature_2m_min")
            val sunrises = dailyObj.optJSONArray("sunrise")
            val sunsets = dailyObj.optJSONArray("sunset")
            val uvs = dailyObj.optJSONArray("uv_index_max")
            val precips = dailyObj.optJSONArray("precipitation_sum")
            val probs = dailyObj.optJSONArray("precipitation_probability_max")
            val winds = dailyObj.optJSONArray("wind_speed_10m_max")
            val count = dates?.length() ?: 0
            for (i in 0 until count) {
                dailyList += DailyForecast(
                    dateIso = dates!!.optString(i, ""),
                    weatherCode = codes?.optInt(i, -1) ?: -1,
                    tempMaxC = maxs?.optDouble(i, 0.0) ?: 0.0,
                    tempMinC = mins?.optDouble(i, 0.0) ?: 0.0,
                    sunriseIso = sunrises?.optString(i, "") ?: "",
                    sunsetIso = sunsets?.optString(i, "") ?: "",
                    uvIndexMax = uvs?.optDouble(i, 0.0) ?: 0.0,
                    precipSumMm = precips?.optDouble(i, 0.0) ?: 0.0,
                    precipProbMax = probs?.optInt(i, 0) ?: 0,
                    windSpeedMaxKmh = winds?.optDouble(i, 0.0) ?: 0.0
                )
            }
        }

        val currentTime = curObj.optString("time", "")
        // Both timestamps are in the selected city's local time.
        val currentHour = currentTime.take(13)
        val currentHourIdx = hourlyList.indexOfFirst { it.timeIso >= currentHour }
            .let { if (it < 0) hourlyList.size else it }
        val trimmedHourly = hourlyList.drop(currentHourIdx).take(48)

        val hourlyUvs = hourlyObj?.optJSONArray("uv_index")
        val hourlyVis = hourlyObj?.optJSONArray("visibility")
        val curUv = curObj.optDouble("uv_index", Double.NaN)
            .takeIf { it.isFinite() }
            ?: hourlyUvs?.optDouble(currentHourIdx, 0.0)
            ?: dailyList.firstOrNull()?.uvIndexMax
            ?: 0.0
        val curVis = hourlyVis?.optDouble(currentHourIdx, 16000.0) ?: 16000.0

        val current = CurrentConditions(
            valid = true,
            observedAtIso = currentTime,
            temperatureC = curObj.optDouble("temperature_2m", 0.0),
            apparentTempC = curObj.optDouble("apparent_temperature", 0.0),
            humidityPercent = curObj.optInt("relative_humidity_2m", 0),
            precipitationMm = curObj.optDouble("precipitation", 0.0),
            weatherCode = curObj.optInt("weather_code", -1),
            cloudCoverPercent = curObj.optInt("cloud_cover", 0),
            pressureHpa = curObj.optDouble("pressure_msl", 1013.25),
            windSpeedKmh = curObj.optDouble("wind_speed_10m", 0.0),
            windDirectionDeg = curObj.optInt("wind_direction_10m", 0),
            windGustsKmh = curObj.optDouble("wind_gusts_10m", 0.0),
            uvIndex = curUv,
            visibilityMeters = curVis,
            isDay = curObj.optInt("is_day", 1) == 1
        )
        val tz = root.optString("timezone", location.timezone)
        return WeatherSnapshot(
            location = location.copy(timezone = tz),
            current = current,
            hourly = trimmedHourly,
            daily = dailyList,
            fetchedAtMillis = System.currentTimeMillis()
        )
    }

    fun parseNwsAlerts(json: String): List<WeatherAlert> {
        val root = JSONObject(json)
        val features = root.getJSONArray("features")
        val out = mutableListOf<WeatherAlert>()
        for (i in 0 until features.length()) {
            val f = features.optJSONObject(i) ?: continue
            val p = f.optJSONObject("properties") ?: continue
            val event = p.optString("event", "").trim()
            if (event.isBlank()) continue
            out += WeatherAlert(
                id = f.optString("id", "nws-$i"),
                event = event,
                severity = p.optString("severity", "Moderate"),
                urgency = p.optString("urgency", ""),
                headline = p.optString("headline", ""),
                description = p.optString("description", "").trim(),
                instruction = p.optString("instruction", "").trim(),
                areaDesc = p.optString("areaDesc", ""),
                senderName = p.optString("senderName", "NWS"),
                expiresIso = p.optString("expires", "")
            )
        }
        return out
    }

    fun parseEcccAlerts(json: String): List<WeatherAlert> {
        val root = JSONObject(json)
        val features = root.getJSONArray("features")
        val out = mutableListOf<WeatherAlert>()
        for (i in 0 until features.length()) {
            val f = features.optJSONObject(i) ?: continue
            val p = f.optJSONObject("properties") ?: continue
            val event = p.optString("alert_name_en", p.optString("event", "")).trim()
            if (event.isBlank()) continue
            val type = p.optString("alert_type", "").lowercase(Locale.US)
            val severity = when {
                type.contains("warning") -> "Severe"
                type.contains("watch") -> "Moderate"
                else -> "Minor"
            }
            out += WeatherAlert(
                id = f.optString("id", "eccc-$i"),
                event = event,
                severity = severity,
                headline = p.optString("headline_en", event),
                description = p.optString("alert_text_en", p.optString("description_en", "")).trim(),
                areaDesc = p.optString("area_name_en", ""),
                senderName = "Environment Canada",
                expiresIso = p.optString("expiry_datetime", "")
            )
        }
        return out
    }

    fun parseDwdAlerts(json: String): List<WeatherAlert> {
        val root = JSONObject(json)
        val features = root.getJSONArray("features")
        val out = mutableListOf<WeatherAlert>()
        for (i in 0 until features.length()) {
            val f = features.optJSONObject(i) ?: continue
            val p = f.optJSONObject("properties") ?: continue
            val event = p.optString("EVENT", p.optString("HEADLINE", "")).trim()
            if (event.isBlank()) continue
            val rawSev = p.optString("SEVERITY", "Moderate")
            val severity = when (rawSev.lowercase(Locale.US)) {
                "extreme" -> "Extreme"
                "severe" -> "Severe"
                "minor" -> "Minor"
                else -> "Moderate"
            }
            out += WeatherAlert(
                id = f.optString("id", "dwd-$i"),
                event = event,
                severity = severity,
                headline = p.optString("HEADLINE", event),
                description = p.optString("DESCRIPTION", "").trim(),
                instruction = p.optString("INSTRUCTION", "").trim(),
                areaDesc = p.optString("AREADESC", ""),
                senderName = "Deutscher Wetterdienst (DWD)",
                expiresIso = p.optString("EXPIRES", "")
            )
        }
        return out
    }

    fun parseAirQualityResponse(json: String): AirQuality {
        val root = JSONObject(json)
        val cur = root.optJSONObject("current") ?: return AirQuality(valid = false)
        return AirQuality(
            valid = true,
            usAqi = cur.optDouble("us_aqi", 0.0),
            europeanAqi = cur.optDouble("european_aqi", 0.0),
            pm25 = cur.optDouble("pm2_5", 0.0),
            pm10 = cur.optDouble("pm10", 0.0),
            ozone = cur.optDouble("ozone", 0.0),
            nitrogenDioxide = cur.optDouble("nitrogen_dioxide", 0.0),
            uvIndex = cur.optDouble("uv_index", 0.0)
        )
    }

    fun parseMarineResponse(json: String): MarineConditions {
        val root = JSONObject(json)
        val cur = root.optJSONObject("current") ?: return MarineConditions(valid = true, available = false)
        val wave = cur.optDouble("wave_height", Double.NaN)
        if (!wave.isFinite()) {
            return MarineConditions(valid = true, available = false)
        }
        return MarineConditions(
            valid = true,
            available = true,
            waveHeightM = wave,
            waveDirectionDeg = cur.optInt("wave_direction", 0),
            wavePeriodSec = cur.optDouble("wave_period", 0.0),
            swellHeightM = cur.optDouble("swell_wave_height", 0.0).let { if (it.isFinite()) it else 0.0 },
            swellDirectionDeg = cur.optInt("swell_wave_direction", 0),
            swellPeriodSec = cur.optDouble("swell_wave_period", 0.0).let { if (it.isFinite()) it else 0.0 }
        )
    }

    private fun readKpValue(value: Any?): Double? {
        val kp = when (value) {
            is Number -> value.toDouble()
            is String -> value.trim().toDoubleOrNull()
            else -> null
        } ?: return null
        return if (kp.isFinite() && kp in 0.0..9.5) kp else null
    }

    fun parseSwpcKpIndex(json: String): SpaceWeatherSummary {
        val arr = JSONArray(json)
        val readings = mutableListOf<KpReading>()
        for (i in 0 until arr.length()) {
            val item = arr.opt(i) ?: continue
            when (item) {
                is JSONObject -> {
                    var kp: Double? = null
                    for (key in listOf("Kp", "kp_index", "kp", "KP")) {
                        if (item.has(key)) {
                            kp = readKpValue(item.opt(key))
                            if (kp != null) break
                        }
                    }
                    if (kp != null) {
                        val tag = item.optString("time_tag", "")
                        readings += KpReading(timeTag = tag, kp = kp)
                    }
                }
                is JSONArray -> {
                    if (item.length() >= 2) {
                        val kp = readKpValue(item.opt(1))
                        if (kp != null) {
                            val tag = item.optString(0, "")
                            readings += KpReading(timeTag = tag, kp = kp)
                        }
                    }
                }
            }
        }
        val latest = readings.lastOrNull() ?: return SpaceWeatherSummary(valid = false)
        return SpaceWeatherSummary(
            valid = true,
            kpIndex = latest.kp,
            geomagneticScale = WeatherUtils.geomagneticScaleForKp(latest.kp),
            observedAt = latest.timeTag,
            history = readings.takeLast(12)
        )
    }

    fun parseMarsWeatherResponse(json: String): MarsWeatherSummary {
        val root = JSONObject(json)
        val solKeys = root.optJSONArray("sol_keys")
        if (solKeys == null || solKeys.length() == 0) {
            return MarsWeatherSummary(
                valid = false,
                statusMessage = "No recent NASA InSight sol telemetry available."
            )
        }
        val sols = mutableListOf<MarsSolWeather>()
        for (i in 0 until solKeys.length()) {
            val solKey = solKeys.optString(i, "")
            val solObj = root.optJSONObject(solKey) ?: continue
            val at = solObj.optJSONObject("AT")
            val pre = solObj.optJSONObject("PRE")
            val hws = solObj.optJSONObject("HWS")
            sols += MarsSolWeather(
                sol = solKey,
                season = solObj.optString("Season", "Unknown"),
                minTempC = at?.optDouble("mn", Double.NaN)?.takeIf { it.isFinite() },
                maxTempC = at?.optDouble("mx", Double.NaN)?.takeIf { it.isFinite() },
                avgTempC = at?.optDouble("av", Double.NaN)?.takeIf { it.isFinite() },
                pressurePa = pre?.optDouble("av", Double.NaN)?.takeIf { it.isFinite() },
                windSpeedMs = hws?.optDouble("av", Double.NaN)?.takeIf { it.isFinite() },
                firstUtc = solObj.optString("First_UTC", "")
            )
        }
        return MarsWeatherSummary(
            valid = sols.isNotEmpty(),
            sols = sols.reversed(),
            statusMessage = if (sols.isEmpty()) "No sol data returned." else ""
        )
    }

    fun parseGitHubRelease(json: String, currentVersion: String): UpdateCheckResult {
        val root = JSONObject(json)
        val tagName = root.optString("tag_name", "").trim()
        require(Regex("""[vV]?\d+\.\d+\.\d+""").matches(tagName) &&
            !root.optBoolean("prerelease") && !root.optBoolean("draft")) { "Invalid release metadata" }
        val releases = "https://github.com/lord3nd3r/fairweather/releases"
        val htmlUrl = root.optString("html_url", "https://github.com/lord3nd3r/fairweather/releases")
        val body = root.optString("body", "").trim()
        val assets = root.optJSONArray("assets")
        var apkUrl: String? = null
        if (assets != null) {
            for (i in 0 until assets.length()) {
                val asset = assets.optJSONObject(i) ?: continue
                val name = asset.optString("name", "")
                val dl = asset.optString("browser_download_url", "")
                if (Regex("""[A-Za-z0-9_.-]+\.apk""").matches(name) && dl == "$releases/download/$tagName/$name") {
                    apkUrl = dl
                    break
                }
            }
        }
        val safeReleaseUrl = if (htmlUrl == "$releases/tag/$tagName") {
            htmlUrl
        } else {
            "https://github.com/lord3nd3r/fairweather/releases"
        }
        val newer = tagName.isNotBlank() && WeatherUtils.isNewerVersion(tagName, currentVersion)
        return UpdateCheckResult(
            latestVersion = tagName.ifBlank { currentVersion },
            currentVersion = currentVersion,
            isUpdateAvailable = newer,
            releaseUrl = safeReleaseUrl,
            apkDownloadUrl = apkUrl,
            releaseNotes = body
        )
    }
}
