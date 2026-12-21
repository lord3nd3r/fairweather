package io.github.lord3nd3r.fairweather

import io.github.lord3nd3r.fairweather.data.WeatherParsers
import io.github.lord3nd3r.fairweather.model.*
import io.github.lord3nd3r.fairweather.util.WeatherUtils
import org.junit.Assert.*
import org.junit.Test
import java.time.Instant

class FairweatherUnitTest {

    @Test
    fun unitConversionsAndFormatting() {
        assertEquals(32.0, WeatherUtils.celsiusToFahrenheit(0.0), 0.01)
        assertEquals(212.0, WeatherUtils.celsiusToFahrenheit(100.0), 0.01)
        assertEquals("68°F", WeatherUtils.formatTemp(20.0, TempUnit.FAHRENHEIT))
        assertEquals("20°C", WeatherUtils.formatTemp(20.0, TempUnit.CELSIUS))
        assertEquals("10 mph NE", WeatherUtils.formatWind(16.0934, 45, WindUnit.MPH))
        assertEquals("16 km/h N", WeatherUtils.formatWind(16.0, 0, WindUnit.KMH))
        assertEquals("29.92 inHg", WeatherUtils.formatPressure(1013.25, PressureUnit.INHG))
        assertEquals("1013 hPa", WeatherUtils.formatPressure(1013.25, PressureUnit.HPA))
    }

    @Test
    fun compassDirections() {
        assertEquals("N", WeatherUtils.compassDirection(0))
        assertEquals("N", WeatherUtils.compassDirection(360))
        assertEquals("E", WeatherUtils.compassDirection(90))
        assertEquals("S", WeatherUtils.compassDirection(180))
        assertEquals("W", WeatherUtils.compassDirection(270))
        assertEquals("NW", WeatherUtils.compassDirection(315))
    }

    @Test
    fun parseOpenMeteoForecast() {
        val json = """
            {
              "timezone": "America/Los_Angeles",
              "current": {
                "time": "2026-12-20T14:00",
                "temperature_2m": 10.5,
                "relative_humidity_2m": 82,
                "apparent_temperature": 8.9,
                "is_day": 1,
                "precipitation": 0.4,
                "weather_code": 61,
                "cloud_cover": 90,
                "pressure_msl": 1012.4,
                "wind_speed_10m": 18.0,
                "wind_direction_10m": 210,
                "wind_gusts_10m": 28.0
              },
              "hourly": {
                "time": ["2026-12-20T14:00", "2026-12-20T15:00"],
                "temperature_2m": [10.5, 11.0],
                "apparent_temperature": [8.9, 9.5],
                "precipitation_probability": [70, 60],
                "precipitation": [0.4, 0.2],
                "weather_code": [61, 61],
                "wind_speed_10m": [18.0, 16.0],
                "uv_index": [1.2, 0.8],
                "visibility": [12000.0, 14000.0],
                "is_day": [1, 1]
              },
              "daily": {
                "time": ["2026-12-20"],
                "weather_code": [61],
                "temperature_2m_max": [12.0],
                "temperature_2m_min": [5.0],
                "sunrise": ["2026-12-20T07:54"],
                "sunset": ["2026-12-20T16:20"],
                "uv_index_max": [1.5],
                "precipitation_sum": [6.2],
                "precipitation_probability_max": [85],
                "wind_speed_10m_max": [22.0]
              }
            }
        """.trimIndent()

        val snap = WeatherParsers.parseForecastResponse(json, SavedLocation.DEFAULT_SEATTLE)
        assertTrue(snap.current.valid)
        assertEquals(10.5, snap.current.temperatureC, 0.01)
        assertEquals(82, snap.current.humidityPercent)
        assertEquals(61, snap.current.weatherCode)
        assertEquals(2, snap.hourly.size)
        assertEquals(1, snap.daily.size)
        assertEquals(85, snap.daily[0].precipProbMax)
    }

    @Test
    fun currentHourUsesObservationTimeAndDoesNotWrapToMidnight() {
        val json = """{
            "current":{"time":"2026-12-20T14:45","temperature_2m":10},
            "hourly":{"time":["2026-12-20T13:00","2026-12-20T14:00","2026-12-20T15:00"],
                "temperature_2m":[8,10,11],"uv_index":[3,2,1],"visibility":[9000,8000,7000]}
        }"""
        val location = SavedLocation.DEFAULT_SEATTLE
        val snap = WeatherParsers.parseForecastResponse(json, location)
        assertEquals("2026-12-20T14:00", snap.hourly.first().timeIso)
        assertEquals(2.0, snap.current.uvIndex, 0.01)
        assertEquals(8000.0, snap.current.visibilityMeters, 0.01)
        assertTrue(WeatherParsers.parseForecastResponse(json.replace("14:45", "16:00"), location).hourly.isEmpty())
    }

    @Test
    fun rejectInvalidLocationsAndMissingTemperatures() {
        val json = """{"results":[{"name":"Invalid","latitude":91,"longitude":0}]}"""
        assertTrue(WeatherParsers.parseGeocodingResponse(json).isEmpty())
        assertThrows(IllegalArgumentException::class.java) {
            WeatherParsers.parseForecastResponse("""{"current":{"temperature_2m":null}}""", SavedLocation.DEFAULT_SEATTLE)
        }
    }

    @Test
    fun releaseDownloadMustMatchRepositoryAndTag() {
        val json = """{"tag_name":"v1.2.3","assets":[{"name":"app.apk",
            "browser_download_url":"https://github.com/other/repo/releases/download/v1.2.3/app.apk"}]}"""
        assertNull(WeatherParsers.parseGitHubRelease(json, "1.2.2").apkDownloadUrl)
        assertThrows(IllegalArgumentException::class.java) {
            WeatherParsers.parseGitHubRelease("{}", "1.2.2")
        }
    }

    @Test
    fun parseSwpcKpBothFormats() {
        val objectFormat = """
            [
              {"time_tag":"2026-12-20T18:00:00","Kp":2.67,"a_running":12,"station_count":7},
              {"time_tag":"2026-12-20T21:00:00","Kp":5.33,"a_running":56,"station_count":8}
            ]
        """.trimIndent()
        val parsedObj = WeatherParsers.parseSwpcKpIndex(objectFormat)
        assertTrue(parsedObj.valid)
        assertEquals(5.33, parsedObj.kpIndex, 0.01)
        assertEquals("G1 Minor Storm", parsedObj.geomagneticScale)
        assertEquals(2, parsedObj.history.size)

        val legacyArrayFormat = """
            [
              ["time_tag", "Kp", "a_running", "station_count"],
              ["2026-12-20 18:00:00.000", "2.00", "7", "8"],
              ["2026-12-20 21:00:00.000", "6.33", "94", "8"]
            ]
        """.trimIndent()
        val parsedArr = WeatherParsers.parseSwpcKpIndex(legacyArrayFormat)
        assertTrue(parsedArr.valid)
        assertEquals(6.33, parsedArr.kpIndex, 0.01)
        assertEquals("G2 Moderate Storm", parsedArr.geomagneticScale)
        assertEquals(2, parsedArr.history.size)
    }

    @Test
    fun parseInternationalAlerts() {
        val nwsJson = """
            {
              "features": [
                {
                  "id": "nws-1",
                  "properties": {
                    "event": "Wind Advisory",
                    "severity": "Moderate",
                    "headline": "Wind Advisory in effect until 8 PM PST",
                    "description": "Gusts up to 45 mph expected.",
                    "areaDesc": "Seattle and Vicinity"
                  }
                }
              ]
            }
        """.trimIndent()
        val nws = WeatherParsers.parseNwsAlerts(nwsJson)
        assertEquals(1, nws.size)
        assertEquals("Wind Advisory", nws[0].event)

        val ecccJson = """
            {
              "features": [
                {
                  "id": "eccc-1",
                  "properties": {
                    "alert_name_en": "Rainfall Warning",
                    "alert_type": "warning",
                    "alert_text_en": "Heavy rain expected across Vancouver."
                  }
                }
              ]
            }
        """.trimIndent()
        val eccc = WeatherParsers.parseEcccAlerts(ecccJson)
        assertEquals(1, eccc.size)
        assertEquals("Severe", eccc[0].severity)

        val dwdJson = """
            {
              "features": [
                {
                  "id": "dwd-1",
                  "properties": {
                    "EVENT": "STURMBÖEN",
                    "SEVERITY": "Severe",
                    "HEADLINE": "Amtliche WARNUNG vor STURMBÖEN",
                    "DESCRIPTION": "Es treten Sturmböen auf."
                  }
                }
              ]
            }
        """.trimIndent()
        val dwd = WeatherParsers.parseDwdAlerts(dwdJson)
        assertEquals(1, dwd.size)
        assertEquals("STURMBÖEN", dwd[0].event)
    }

    @Test
    fun snarkyCommentaryMatchesConditions() {
        val alertLine = WeatherUtils.snarkyCommentary(
            CurrentConditions(valid = true, temperatureC = 20.0, weatherCode = 0),
            hasAlert = true,
            variantIndex = 0
        )
        assertTrue(alertLine.contains("alert", ignoreCase = true))

        val stormLine = WeatherUtils.snarkyCommentary(
            CurrentConditions(valid = true, temperatureC = 22.0, weatherCode = 95),
            hasAlert = false,
            variantIndex = 0
        )
        assertTrue(stormLine.contains("Thunderstorm", ignoreCase = true))

        val noDataLine = WeatherUtils.snarkyCommentary(
            CurrentConditions(valid = false),
            hasAlert = false,
            variantIndex = 0
        )
        assertTrue(noDataLine.contains("No weather data", ignoreCase = true))
    }

    @Test
    fun parseGitHubReleaseAndSemver() {
        assertTrue(WeatherUtils.isNewerVersion("v1.2.0", "1.1.1"))
        assertFalse(WeatherUtils.isNewerVersion("v1.1.1", "1.1.1"))
        assertFalse(WeatherUtils.isNewerVersion("v1.0.9", "1.1.1"))

        val ghJson = """
            {
              "tag_name": "v1.2.0",
              "html_url": "https://github.com/lord3nd3r/fairweather/releases/tag/v1.2.0",
              "assets": [
                {"name": "fairweather-1.2.0-linux-x86_64.AppImage", "browser_download_url": "https://github.com/lord3nd3r/fairweather/releases/download/v1.2.0/fairweather-1.2.0-linux-x86_64.AppImage"},
                {"name": "fairweather-1.2.0-android.apk", "browser_download_url": "https://github.com/lord3nd3r/fairweather/releases/download/v1.2.0/fairweather-1.2.0-android.apk"}
              ]
            }
        """.trimIndent()
        val update = WeatherParsers.parseGitHubRelease(ghJson, "1.1.1")
        assertTrue(update.isUpdateAvailable)
        assertEquals("https://github.com/lord3nd3r/fairweather/releases/download/v1.2.0/fairweather-1.2.0-android.apk", update.apkDownloadUrl)
    }

    @Test
    fun moonPhaseCalculationIsValid() {
        val moon = WeatherUtils.calculateMoonInfo(Instant.parse("2026-12-20T22:00:00Z"))
        assertTrue(moon.illuminationPercent in 0.0..100.0)
        assertTrue(moon.ageDays in 0.0..29.6)
        assertTrue(moon.phaseName.isNotBlank())
    }
}
