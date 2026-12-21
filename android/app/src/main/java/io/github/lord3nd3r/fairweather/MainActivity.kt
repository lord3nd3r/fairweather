package io.github.lord3nd3r.fairweather

import android.Manifest
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.clickable
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.viewmodel.compose.viewModel
import io.github.lord3nd3r.fairweather.data.DeviceLocationHelper
import io.github.lord3nd3r.fairweather.model.ThemeMode
import io.github.lord3nd3r.fairweather.ui.WeatherViewModel
import io.github.lord3nd3r.fairweather.ui.screens.*
import io.github.lord3nd3r.fairweather.ui.theme.FairweatherTheme

private enum class MainTab(val label: String, val icon: ImageVector) {
    WEATHER("Weather", Icons.Rounded.WbSunny),
    RADAR("Radar", Icons.Rounded.Radar),
    EXTRAS("Extras", Icons.Rounded.Air),
    SPACE("Space", Icons.Rounded.AutoAwesome)
}

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        setContent {
            FairweatherApp()
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun FairweatherApp(vm: WeatherViewModel = viewModel()) {
    val state by vm.uiState.collectAsStateWithLifecycle()
    val context = LocalContext.current
    var currentTab by remember { mutableStateOf(MainTab.WEATHER) }
    var radarRefresh by remember { mutableIntStateOf(0) }
    var showLocations by remember { mutableStateOf(false) }
    var showSettings by remember { mutableStateOf(false) }

    val locationPermissionLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.RequestMultiplePermissions()
    ) { grants ->
        val granted = grants[Manifest.permission.ACCESS_FINE_LOCATION] == true ||
            grants[Manifest.permission.ACCESS_COARSE_LOCATION] == true
        if (granted) {
            vm.useCurrentGpsLocation()
        } else {
            vm.locationPermissionDenied()
        }
    }

    val isDark = when (state.settings.themeMode) {
        ThemeMode.DARK -> true
        ThemeMode.LIGHT -> false
        ThemeMode.SYSTEM -> isSystemInDarkTheme()
    }

    FairweatherTheme(themeMode = state.settings.themeMode) {
        Scaffold(
            topBar = {
                TopAppBar(
                    colors = TopAppBarDefaults.topAppBarColors(
                        containerColor = MaterialTheme.colorScheme.background
                    ),
                    title = {
                        Surface(
                            shape = RoundedCornerShape(50),
                            color = MaterialTheme.colorScheme.surface,
                            border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline.copy(alpha = 0.55f)),
                            modifier = Modifier.clickable { showLocations = true }
                        ) {
                            Row(
                                modifier = Modifier.padding(horizontal = 12.dp, vertical = 7.dp),
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(6.dp)
                            ) {
                                Icon(
                                    imageVector = if (state.activeLocation.isCurrentGps) Icons.Rounded.MyLocation else Icons.Rounded.LocationOn,
                                    contentDescription = null,
                                    tint = MaterialTheme.colorScheme.primary,
                                    modifier = Modifier.size(16.dp)
                                )
                                Text(
                                    text = state.activeLocation.displayName(),
                                    style = MaterialTheme.typography.titleMedium,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                                Icon(
                                    imageVector = Icons.Rounded.KeyboardArrowDown,
                                    contentDescription = "Switch location",
                                    tint = MaterialTheme.colorScheme.onSurfaceVariant,
                                    modifier = Modifier.size(18.dp)
                                )
                            }
                        }
                    },
                    actions = {
                        IconButton(onClick = {
                            if (currentTab == MainTab.RADAR) radarRefresh++ else vm.refreshAll()
                        }) {
                            Icon(Icons.Rounded.Refresh, contentDescription = "Refresh weather")
                        }
                        IconButton(onClick = { showSettings = true }) {
                            Icon(Icons.Rounded.Settings, contentDescription = "Settings")
                        }
                    }
                )
            },
            bottomBar = {
                NavigationBar(
                    containerColor = MaterialTheme.colorScheme.surface,
                    tonalElevation = 0.dp
                ) {
                    MainTab.entries.forEach { tab ->
                        NavigationBarItem(
                            selected = currentTab == tab,
                            onClick = { currentTab = tab },
                            icon = { Icon(tab.icon, contentDescription = tab.label) },
                            label = { Text(tab.label) }
                        )
                    }
                }
            }
        ) { innerPadding ->
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .padding(innerPadding)
            ) {
                when (currentTab) {
                    MainTab.WEATHER -> WeatherScreen(
                        state = state,
                        onRefresh = { vm.refreshAll() },
                        onNextSnark = { vm.nextSnarkyVariant() }
                    )
                    MainTab.RADAR -> RadarScreen(
                        location = state.activeLocation,
                        isDarkTheme = isDark,
                        refreshRequest = radarRefresh
                    )
                    MainTab.EXTRAS -> ExtrasScreen(state = state)
                    MainTab.SPACE -> SpaceScreen(
                        state = state,
                        onOpenSettings = { showSettings = true }
                    )
                }
            }
        }

        LaunchedEffect(state.isLocatingGps, state.gpsError) {
            if (!state.isLocatingGps && state.gpsError == null && state.activeLocation.isCurrentGps) {
                showLocations = false
            }
        }
        if (showLocations) {
            LocationsSheet(
                state = state,
                onDismiss = { showLocations = false },
                onSearchQueryChange = { vm.updateSearchQuery(it) },
                onSelectLocation = { vm.selectLocation(it) },
                onRemoveLocation = { vm.removeLocation(it) },
                onUseCurrentGps = {
                    if (DeviceLocationHelper.hasLocationPermission(context)) {
                        vm.useCurrentGpsLocation()
                    } else {
                        locationPermissionLauncher.launch(
                            arrayOf(
                                Manifest.permission.ACCESS_COARSE_LOCATION,
                                Manifest.permission.ACCESS_FINE_LOCATION
                            )
                        )
                    }
                }
            )
        }

        if (showSettings) {
            SettingsSheet(
                state = state,
                onDismiss = { showSettings = false },
                onUpdateSettings = { vm.updateSettings(it) },
                onCheckUpdates = { vm.checkForUpdates() }
            )
        }
    }
}
