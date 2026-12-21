package io.github.lord3nd3r.fairweather.ui.screens

import android.content.Intent
import android.net.Uri
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.OpenInNew
import androidx.compose.material.icons.rounded.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import io.github.lord3nd3r.fairweather.BuildConfig
import io.github.lord3nd3r.fairweather.model.*
import io.github.lord3nd3r.fairweather.ui.WeatherUiState
import io.github.lord3nd3r.fairweather.ui.components.DonateBrand
import io.github.lord3nd3r.fairweather.ui.components.DonateBrandIcon

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun SettingsSheet(
    state: WeatherUiState,
    onDismiss: () -> Unit,
    onUpdateSettings: ((AppSettings) -> AppSettings) -> Unit,
    onCheckUpdates: () -> Unit
) {
    val context = LocalContext.current
    val settings = state.settings
    var nasaKeyDraft by remember(settings.nasaApiKey) { mutableStateOf(settings.nasaApiKey) }

    fun openUrl(url: String) {
        runCatching {
            context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)))
        }
    }

    ModalBottomSheet(
        onDismissRequest = onDismiss,
        containerColor = MaterialTheme.colorScheme.surface
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .verticalScroll(rememberScrollState())
                .padding(horizontal = 18.dp)
                .padding(bottom = 32.dp),
            verticalArrangement = Arrangement.spacedBy(16.dp)
        ) {
            Text("Settings", style = MaterialTheme.typography.headlineMedium)

            // Units
            SettingsSectionHeader("Units")
            SettingChipRow(
                title = "Temperature",
                options = TempUnit.entries.map { it to it.symbol },
                selected = settings.tempUnit,
                onSelect = { u -> onUpdateSettings { it.copy(tempUnit = u) } }
            )
            SettingChipRow(
                title = "Wind Speed",
                options = WindUnit.entries.map { it to it.label },
                selected = settings.windUnit,
                onSelect = { u -> onUpdateSettings { it.copy(windUnit = u) } }
            )
            SettingChipRow(
                title = "Pressure",
                options = PressureUnit.entries.map { it to it.label },
                selected = settings.pressureUnit,
                onSelect = { u -> onUpdateSettings { it.copy(pressureUnit = u) } }
            )

            // Appearance
            SettingsSectionHeader("Appearance")
            SettingChipRow(
                title = "Theme",
                options = ThemeMode.entries.map { it to it.label },
                selected = settings.themeMode,
                onSelect = { t -> onUpdateSettings { it.copy(themeMode = t) } }
            )

            // Personality & Extras
            SettingsSectionHeader("Preferences")
            Surface(
                shape = RoundedCornerShape(16.dp),
                color = MaterialTheme.colorScheme.surfaceVariant.copy(alpha = 0.45f)
            ) {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(horizontal = 14.dp, vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    Column(modifier = Modifier.weight(1f).padding(end = 12.dp)) {
                        Text("Abuse Me Commentary", style = MaterialTheme.typography.titleMedium)
                        Text(
                            text = "Show snarky weather roasts on the home screen",
                            style = MaterialTheme.typography.labelSmall,
                            color = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                    }
                    Switch(
                        checked = settings.snarkyMode,
                        onCheckedChange = { enabled -> onUpdateSettings { it.copy(snarkyMode = enabled) } }
                    )
                }
            }

            OutlinedTextField(
                value = nasaKeyDraft,
                onValueChange = { nasaKeyDraft = it },
                label = { Text("NASA API Key (optional, for Mars Weather)") },
                placeholder = { Text("Leave blank to use DEMO_KEY") },
                singleLine = true,
                shape = RoundedCornerShape(14.dp),
                trailingIcon = {
                    if (nasaKeyDraft != settings.nasaApiKey) {
                        TextButton(onClick = { onUpdateSettings { it.copy(nasaApiKey = nasaKeyDraft.trim()) } }) {
                            Text("Save")
                        }
                    }
                },
                modifier = Modifier.fillMaxWidth()
            )

            // Updates
            SettingsSectionHeader("Updates")
            Surface(
                shape = RoundedCornerShape(16.dp),
                color = MaterialTheme.colorScheme.surfaceVariant.copy(alpha = 0.45f),
                border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline.copy(alpha = 0.4f))
            ) {
                Column(modifier = Modifier.fillMaxWidth().padding(14.dp)) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Column(modifier = Modifier.weight(1f)) {
                            Text("Fairweather v${BuildConfig.VERSION_NAME}", style = MaterialTheme.typography.titleMedium)
                            val subtitle = when {
                                state.isCheckingUpdate -> "Checking GitHub Releases…"
                                state.updateError != null -> state.updateError
                                state.updateCheckResult?.isUpdateAvailable == true ->
                                    "Update available: ${state.updateCheckResult.latestVersion}"
                                state.updateCheckResult != null -> "You're up to date"
                                else -> "Check GitHub Releases for a newer APK"
                            }
                            Text(
                                text = subtitle,
                                style = MaterialTheme.typography.labelMedium,
                                color = if (state.updateCheckResult?.isUpdateAvailable == true) {
                                    MaterialTheme.colorScheme.primary
                                } else {
                                    MaterialTheme.colorScheme.onSurfaceVariant
                                }
                            )
                        }
                        FilledTonalButton(
                            onClick = onCheckUpdates,
                            enabled = !state.isCheckingUpdate
                        ) {
                            Text(if (state.isCheckingUpdate) "Checking" else "Check")
                        }
                    }
                    val res = state.updateCheckResult
                    if (res != null && res.isUpdateAvailable) {
                        Spacer(Modifier.height(10.dp))
                        Button(
                            onClick = { openUrl(res.apkDownloadUrl ?: res.releaseUrl) },
                            shape = RoundedCornerShape(12.dp),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Icon(Icons.Rounded.Download, contentDescription = null, modifier = Modifier.size(18.dp))
                            Spacer(Modifier.width(8.dp))
                            Text(if (res.apkDownloadUrl != null) "Download ${res.latestVersion} APK" else "Open Release Page")
                        }
                    }
                }
            }

            // About & Support Development (Pro Material 3 Donate Grid)
            SettingsSectionHeader("About & Support")
            Surface(
                shape = RoundedCornerShape(20.dp),
                color = MaterialTheme.colorScheme.surfaceVariant.copy(alpha = 0.35f),
                border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline.copy(alpha = 0.45f))
            ) {
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(16.dp),
                    verticalArrangement = Arrangement.spacedBy(12.dp)
                ) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Column {
                            Text("Fairweather", style = MaterialTheme.typography.titleLarge)
                            Text(
                                text = "Free & open-source weather app • MIT License",
                                style = MaterialTheme.typography.labelMedium,
                                color = MaterialTheme.colorScheme.onSurfaceVariant
                            )
                        }
                        IconButton(onClick = { openUrl("https://github.com/lord3nd3r/fairweather") }) {
                            Icon(
                                Icons.AutoMirrored.Rounded.OpenInNew,
                                contentDescription = "GitHub repository",
                                tint = MaterialTheme.colorScheme.primary
                            )
                        }
                    }

                    HorizontalDivider(color = MaterialTheme.colorScheme.outline.copy(alpha = 0.3f))

                    Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
                        Text(
                            text = "Support Development",
                            style = MaterialTheme.typography.titleMedium
                        )
                        Text(
                            text = "Fairweather has no ads, subscriptions, or tracking. Optional tips help keep development going.",
                            style = MaterialTheme.typography.labelMedium,
                            color = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                    }

                    // 2x2 Pro Brand-Accented Material 3 Tonal Donate Cards
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        DonateCard(
                            brand = DonateBrand.PAYPAL,
                            label = "PayPal",
                            accent = Color(0xFF0070BA),
                            onClick = { openUrl("https://3nd3r.net/paypal") },
                            modifier = Modifier.weight(1f)
                        )
                        DonateCard(
                            brand = DonateBrand.CASHAPP,
                            label = "Cash App",
                            accent = Color(0xFF00D632),
                            onClick = { openUrl("https://3nd3r.net/cashapp") },
                            modifier = Modifier.weight(1f)
                        )
                    }
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        DonateCard(
                            brand = DonateBrand.VENMO,
                            label = "Venmo",
                            accent = Color(0xFF008CFF),
                            onClick = { openUrl("https://3nd3r.net/venmo") },
                            modifier = Modifier.weight(1f)
                        )
                        DonateCard(
                            brand = DonateBrand.BITCOIN,
                            label = "Bitcoin",
                            accent = Color(0xFFF7931A),
                            onClick = { openUrl("https://3nd3r.net/btc") },
                            modifier = Modifier.weight(1f)
                        )
                    }

                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Text(
                            text = "By Kristopher Craig",
                            style = MaterialTheme.typography.labelSmall,
                            color = MaterialTheme.colorScheme.onSurfaceVariant
                        )
                        Text(
                            text = "3nd3r.net/donate",
                            style = MaterialTheme.typography.labelSmall,
                            color = MaterialTheme.colorScheme.primary,
                            fontWeight = FontWeight.Medium,
                            modifier = Modifier.clickable { openUrl("https://3nd3r.net/donate") }
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun DonateCard(
    brand: DonateBrand,
    label: String,
    accent: Color,
    onClick: () -> Unit,
    modifier: Modifier = Modifier
) {
    Surface(
        modifier = modifier
            .height(54.dp)
            .clickable { onClick() },
        shape = RoundedCornerShape(14.dp),
        color = accent.copy(alpha = 0.12f),
        border = BorderStroke(1.dp, accent.copy(alpha = 0.36f))
    ) {
        Row(
            modifier = Modifier
                .fillMaxSize()
                .padding(horizontal = 12.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            DonateBrandIcon(brand = brand, accentColor = accent, size = 22.dp)
            Text(
                text = label,
                style = MaterialTheme.typography.titleMedium,
                fontWeight = FontWeight.SemiBold,
                modifier = Modifier.weight(1f)
            )
            Icon(
                imageVector = Icons.Rounded.ArrowOutward,
                contentDescription = null,
                tint = accent.copy(alpha = 0.85f),
                modifier = Modifier.size(16.dp)
            )
        }
    }
}

@Composable
private fun SettingsSectionHeader(title: String) {
    Text(
        text = title.uppercase(),
        style = MaterialTheme.typography.labelMedium,
        color = MaterialTheme.colorScheme.primary,
        fontWeight = FontWeight.Bold
    )
}

@Composable
private fun <T> SettingChipRow(
    title: String,
    options: List<Pair<T, String>>,
    selected: T,
    onSelect: (T) -> Unit
) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween
    ) {
        Text(title, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Medium)
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            options.forEach { (value, label) ->
                FilterChip(
                    selected = value == selected,
                    onClick = { onSelect(value) },
                    label = { Text(label, style = MaterialTheme.typography.labelMedium) }
                )
            }
        }
    }
}
