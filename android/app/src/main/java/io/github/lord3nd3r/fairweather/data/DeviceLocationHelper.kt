package io.github.lord3nd3r.fairweather.data

import android.Manifest
import android.annotation.SuppressLint
import android.content.Context
import android.content.pm.PackageManager
import android.location.Geocoder
import android.location.Location
import android.location.LocationManager
import android.os.Build
import android.os.CancellationSignal
import androidx.core.content.ContextCompat
import io.github.lord3nd3r.fairweather.model.SavedLocation
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeoutOrNull
import java.util.Locale
import kotlin.coroutines.resume

object DeviceLocationHelper {

    fun hasLocationPermission(context: Context): Boolean {
        val fine = ContextCompat.checkSelfPermission(
            context, Manifest.permission.ACCESS_FINE_LOCATION
        ) == PackageManager.PERMISSION_GRANTED
        val coarse = ContextCompat.checkSelfPermission(
            context, Manifest.permission.ACCESS_COARSE_LOCATION
        ) == PackageManager.PERMISSION_GRANTED
        return fine || coarse
    }

    @SuppressLint("MissingPermission")
    suspend fun getCurrentSavedLocation(context: Context): SavedLocation? {
        if (!hasLocationPermission(context)) return null
        val lm = context.getSystemService(Context.LOCATION_SERVICE) as? LocationManager ?: return null

        val androidLoc = getFreshOrLastLocation(context, lm) ?: return null
        return reverseGeocode(context, androidLoc.latitude, androidLoc.longitude)
    }

    @SuppressLint("MissingPermission")
    private suspend fun getFreshOrLastLocation(context: Context, lm: LocationManager): Location? {
        val candidates = mutableListOf<String>()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            candidates += LocationManager.FUSED_PROVIDER
        }
        candidates += LocationManager.GPS_PROVIDER
        candidates += LocationManager.NETWORK_PROVIDER
        val providers = candidates.filter { runCatching { lm.isProviderEnabled(it) }.getOrDefault(false) }

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && providers.isNotEmpty()) {
            val fresh = withTimeoutOrNull(7_000L) {
                suspendCancellableCoroutine<Location?> { cont ->
                    val signal = CancellationSignal()
                    cont.invokeOnCancellation { signal.cancel() }
                    runCatching {
                        lm.getCurrentLocation(
                            providers.first(),
                            signal,
                            context.mainExecutor
                        ) { loc ->
                            if (cont.isActive) cont.resume(loc)
                        }
                    }.onFailure {
                        if (cont.isActive) cont.resume(null)
                    }
                }
            }
            if (fresh != null) return fresh
        }

        val allProviders = runCatching { lm.getProviders(true) }.getOrDefault(emptyList())
        return allProviders
            .mapNotNull { p -> runCatching { lm.getLastKnownLocation(p) }.getOrNull() }
            .maxByOrNull { it.time }
    }

    @Suppress("DEPRECATION")
    private suspend fun reverseGeocode(context: Context, lat: Double, lon: Double): SavedLocation =
        withContext(Dispatchers.IO) {
            var city = "Current Location"
            var admin1 = ""
            var country = ""
            var countryCode = ""
            if (Geocoder.isPresent()) {
                runCatching {
                    val geocoder = Geocoder(context, Locale.getDefault())
                    val addresses = geocoder.getFromLocation(lat, lon, 1)
                    val addr = addresses?.firstOrNull()
                    if (addr != null) {
                        city = addr.locality
                            ?: addr.subAdminArea
                            ?: addr.adminArea
                            ?: "Current Location"
                        admin1 = addr.adminArea ?: ""
                        country = addr.countryName ?: ""
                        countryCode = (addr.countryCode ?: "").uppercase(Locale.US)
                    }
                }
            }
            SavedLocation(
                id = "gps-current",
                name = city,
                admin1 = admin1,
                country = country,
                countryCode = countryCode,
                latitude = lat,
                longitude = lon,
                isCurrentGps = true
            )
        }
}
