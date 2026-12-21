package io.github.lord3nd3r.fairweather.data

import android.content.Context
import io.github.lord3nd3r.fairweather.model.*
import org.json.JSONArray
import org.json.JSONObject

class SettingsStore(context: Context) {

    private val prefs = context.getSharedPreferences("fairweather_prefs", Context.MODE_PRIVATE)

    fun loadSettings(): AppSettings {
        return AppSettings(
            tempUnit = enumOrDefault(prefs.getString("temp_unit", null), TempUnit.FAHRENHEIT),
            windUnit = enumOrDefault(prefs.getString("wind_unit", null), WindUnit.MPH),
            pressureUnit = enumOrDefault(prefs.getString("pressure_unit", null), PressureUnit.INHG),
            themeMode = enumOrDefault(prefs.getString("theme_mode", null), ThemeMode.DARK),
            snarkyMode = prefs.getBoolean("snarky_mode", false),
            nasaApiKey = prefs.getString("nasa_api_key", "") ?: ""
        )
    }

    fun saveSettings(settings: AppSettings) {
        prefs.edit()
            .putString("temp_unit", settings.tempUnit.name)
            .putString("wind_unit", settings.windUnit.name)
            .putString("pressure_unit", settings.pressureUnit.name)
            .putString("theme_mode", settings.themeMode.name)
            .putBoolean("snarky_mode", settings.snarkyMode)
            .putString("nasa_api_key", settings.nasaApiKey)
            .apply()
    }

    fun loadLocations(): List<SavedLocation> {
        val raw = prefs.getString("saved_locations", null) ?: return listOf(SavedLocation.DEFAULT_SEATTLE)
        return try {
            val arr = JSONArray(raw)
            val list = mutableListOf<SavedLocation>()
            for (i in 0 until arr.length()) {
                val o = arr.optJSONObject(i) ?: continue
                val lat = o.optDouble("latitude", Double.NaN)
                val lon = o.optDouble("longitude", Double.NaN)
                if (lat !in -90.0..90.0 || lon !in -180.0..180.0 ||
                    o.optString("id").isBlank() || o.optString("name").isBlank()) continue
                list += SavedLocation(
                    id = o.optString("id"),
                    name = o.optString("name"),
                    admin1 = o.optString("admin1"),
                    country = o.optString("country"),
                    countryCode = o.optString("countryCode"),
                    timezone = o.optString("timezone"),
                    latitude = lat,
                    longitude = lon,
                    isCurrentGps = o.optBoolean("isCurrentGps", false)
                )
            }
            if (list.isEmpty()) listOf(SavedLocation.DEFAULT_SEATTLE) else list
        } catch (_: Exception) {
            listOf(SavedLocation.DEFAULT_SEATTLE)
        }
    }

    fun saveLocations(locations: List<SavedLocation>) {
        val arr = JSONArray()
        locations.forEach { loc ->
            arr.put(
                JSONObject().apply {
                    put("id", loc.id)
                    put("name", loc.name)
                    put("admin1", loc.admin1)
                    put("country", loc.country)
                    put("countryCode", loc.countryCode)
                    put("timezone", loc.timezone)
                    put("latitude", loc.latitude)
                    put("longitude", loc.longitude)
                    put("isCurrentGps", loc.isCurrentGps)
                }
            )
        }
        prefs.edit().putString("saved_locations", arr.toString()).apply()
    }

    fun loadActiveLocationId(): String =
        prefs.getString("active_location_id", SavedLocation.DEFAULT_SEATTLE.id)
            ?: SavedLocation.DEFAULT_SEATTLE.id

    fun saveActiveLocationId(id: String) {
        prefs.edit().putString("active_location_id", id).apply()
    }

    private inline fun <reified T : Enum<T>> enumOrDefault(name: String?, default: T): T {
        if (name.isNullOrBlank()) return default
        return runCatching { enumValueOf<T>(name) }.getOrDefault(default)
    }
}
