package io.github.lord3nd3r.fairweather.ui

import android.app.Application
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import io.github.lord3nd3r.fairweather.data.DeviceLocationHelper
import io.github.lord3nd3r.fairweather.data.SettingsStore
import io.github.lord3nd3r.fairweather.data.WeatherRepository
import io.github.lord3nd3r.fairweather.model.*
import kotlinx.coroutines.Job
import kotlinx.coroutines.async
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch

data class WeatherUiState(
    val settings: AppSettings = AppSettings(),
    val locations: List<SavedLocation> = listOf(SavedLocation.DEFAULT_SEATTLE),
    val activeLocation: SavedLocation = SavedLocation.DEFAULT_SEATTLE,
    val snapshot: WeatherSnapshot = WeatherSnapshot(SavedLocation.DEFAULT_SEATTLE),
    val spaceWeather: SpaceWeatherSummary = SpaceWeatherSummary(),
    val marsWeather: MarsWeatherSummary = MarsWeatherSummary(),
    val isLoading: Boolean = false,
    val isLocatingGps: Boolean = false,
    val gpsError: String? = null,
    val snarkyVariant: Int = 0,
    val searchQuery: String = "",
    val searchResults: List<SavedLocation> = emptyList(),
    val isSearching: Boolean = false,
    val updateCheckResult: UpdateCheckResult? = null,
    val isCheckingUpdate: Boolean = false,
    val updateError: String? = null
)

class WeatherViewModel(application: Application) : AndroidViewModel(application) {

    private val repo = WeatherRepository()
    private val store = SettingsStore(application)

    private val _uiState = MutableStateFlow(WeatherUiState())
    val uiState: StateFlow<WeatherUiState> = _uiState.asStateFlow()

    private var searchJob: Job? = null

    init {
        val savedSettings = store.loadSettings()
        val savedLocations = store.loadLocations()
        val activeId = store.loadActiveLocationId()
        val active = savedLocations.find { it.id == activeId } ?: savedLocations.first()

        _uiState.value = WeatherUiState(
            settings = savedSettings,
            locations = savedLocations,
            activeLocation = active,
            snapshot = WeatherSnapshot(active)
        )
        refreshAll()
    }

    fun refreshAll() {
        val loc = _uiState.value.activeLocation
        val nasaKey = _uiState.value.settings.nasaApiKey
        viewModelScope.launch {
            _uiState.update { it.copy(isLoading = true, gpsError = null) }
            try {
                val forecastDef = async { runCatching { repo.fetchForecast(loc) } }
                val alertsDef = async { runCatching { repo.fetchAlerts(loc) } }
                val aqiDef = async { runCatching { repo.fetchAirQuality(loc) } }
                val marineDef = async { runCatching { repo.fetchMarine(loc) } }
                val spaceDef = async { runCatching { repo.fetchSpaceWeather() } }
                val marsDef = async { runCatching { repo.fetchMarsWeather(nasaKey) } }

                val forecastRes = forecastDef.await()
                val alerts = alertsDef.await().getOrDefault(emptyList())
                val aqi = aqiDef.await().getOrDefault(AirQuality())
                val marine = marineDef.await().getOrDefault(MarineConditions(valid = true, available = false))
                val space = spaceDef.await().getOrNull()
                val mars = marsDef.await().getOrNull()

                val baseSnap = forecastRes.getOrElse { err ->
                    _uiState.value.snapshot.copy(
                        location = loc,
                        errorMessage = err.message ?: "Unable to fetch forecast"
                    )
                }
                val mergedSnap = baseSnap.copy(
                    alerts = alerts,
                    airQuality = aqi,
                    marine = marine,
                    errorMessage = if (forecastRes.isSuccess) null else baseSnap.errorMessage
                )

                _uiState.update { st ->
                    st.copy(
                        snapshot = mergedSnap,
                        spaceWeather = space ?: st.spaceWeather,
                        marsWeather = mars ?: st.marsWeather,
                        isLoading = false
                    )
                }
            } catch (e: Exception) {
                _uiState.update { st ->
                    st.copy(
                        snapshot = st.snapshot.copy(errorMessage = e.message ?: "Network error"),
                        isLoading = false
                    )
                }
            }
        }
    }

    fun selectLocation(location: SavedLocation) {
        val currentList = _uiState.value.locations
        val updatedList = if (currentList.any { it.id == location.id }) {
            currentList.map { if (it.id == location.id) location else it }
        } else {
            (listOf(location) + currentList).take(20)
        }
        store.saveLocations(updatedList)
        store.saveActiveLocationId(location.id)
        _uiState.update {
            it.copy(
                locations = updatedList,
                activeLocation = location,
                snapshot = WeatherSnapshot(location),
                searchQuery = "",
                searchResults = emptyList()
            )
        }
        refreshAll()
    }

    fun removeLocation(locationId: String) {
        val remaining = _uiState.value.locations.filterNot { it.id == locationId }
        if (remaining.isEmpty()) return
        val newActive = if (_uiState.value.activeLocation.id == locationId) {
            remaining.first()
        } else {
            _uiState.value.activeLocation
        }
        store.saveLocations(remaining)
        store.saveActiveLocationId(newActive.id)
        val changedActive = newActive.id != _uiState.value.activeLocation.id
        _uiState.update {
            it.copy(locations = remaining, activeLocation = newActive)
        }
        if (changedActive) refreshAll()
    }

    fun useCurrentGpsLocation() {
        viewModelScope.launch {
            _uiState.update { it.copy(isLocatingGps = true, gpsError = null) }
            val loc = DeviceLocationHelper.getCurrentSavedLocation(getApplication())
            if (loc != null) {
                _uiState.update { it.copy(isLocatingGps = false) }
                selectLocation(loc)
            } else {
                _uiState.update {
                    it.copy(
                        isLocatingGps = false,
                        gpsError = "Couldn't get GPS fix. Make sure Location is enabled."
                    )
                }
            }
        }
    }

    fun updateSearchQuery(query: String) {
        _uiState.update { it.copy(searchQuery = query) }
        searchJob?.cancel()
        if (query.trim().length < 2) {
            _uiState.update { it.copy(searchResults = emptyList(), isSearching = false) }
            return
        }
        searchJob = viewModelScope.launch {
            _uiState.update { it.copy(isSearching = true) }
            delay(320)
            val results = runCatching { repo.searchLocations(query) }.getOrDefault(emptyList())
            _uiState.update { it.copy(searchResults = results, isSearching = false) }
        }
    }

    fun nextSnarkyVariant() {
        _uiState.update { it.copy(snarkyVariant = it.snarkyVariant + 1) }
    }

    fun updateSettings(transform: (AppSettings) -> AppSettings) {
        val oldKey = _uiState.value.settings.nasaApiKey
        val updated = transform(_uiState.value.settings)
        store.saveSettings(updated)
        _uiState.update { it.copy(settings = updated) }
        if (oldKey != updated.nasaApiKey) {
            viewModelScope.launch {
                val mars = runCatching { repo.fetchMarsWeather(updated.nasaApiKey) }.getOrNull()
                if (mars != null) _uiState.update { it.copy(marsWeather = mars) }
            }
        }
    }

    fun checkForUpdates() {
        viewModelScope.launch {
            _uiState.update { it.copy(isCheckingUpdate = true, updateError = null) }
            runCatching { repo.checkForUpdates() }
                .onSuccess { res ->
                    _uiState.update { it.copy(updateCheckResult = res, isCheckingUpdate = false) }
                }
                .onFailure { err ->
                    _uiState.update {
                        it.copy(
                            isCheckingUpdate = false,
                            updateError = err.message ?: "Update check failed"
                        )
                    }
                }
        }
    }
}
