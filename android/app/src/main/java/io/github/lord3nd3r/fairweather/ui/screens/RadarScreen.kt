package io.github.lord3nd3r.fairweather.ui.screens

import android.annotation.SuppressLint
import android.webkit.JavascriptInterface
import android.webkit.WebSettings
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import io.github.lord3nd3r.fairweather.model.SavedLocation
import org.json.JSONObject

class RadarJsBridge(
    private val onStatus: (label: String, count: Int, index: Int, playing: Boolean) -> Unit
) {
    @JavascriptInterface
    fun onMapEvent(event: String, payloadJson: String) {
        if (event == "radar_status") {
            runCatching {
                val obj = JSONObject(payloadJson)
                onStatus(
                    obj.optString("label", ""),
                    obj.optInt("count", 0),
                    obj.optInt("index", 0),
                    obj.optBoolean("playing", false)
                )
            }
        }
    }
}

private data class RadarOverlayChip(
    val key: String,
    val label: String
)

private val OVERLAY_CHIPS = listOf(
    RadarOverlayChip("radar", "Radar"),
    RadarOverlayChip("alerts", "Alerts"),
    RadarOverlayChip("gibsIr", "IR Clouds"),
    RadarOverlayChip("gibsImerg", "IMERG Precip"),
    RadarOverlayChip("gibsSnow", "Snow Cover"),
    RadarOverlayChip("aurora", "Aurora"),
    RadarOverlayChip("hazards", "Hazards")
)

@SuppressLint("SetJavaScriptEnabled")
@Composable
fun RadarScreen(
    location: SavedLocation,
    isDarkTheme: Boolean,
    modifier: Modifier = Modifier
) {
    var webView by remember { mutableStateOf<WebView?>(null) }
    var pageLoaded by remember { mutableStateOf(false) }
    var frameLabel by remember { mutableStateOf("Loading radar…") }
    var frameCount by remember { mutableIntStateOf(0) }
    var frameIndex by remember { mutableIntStateOf(0) }
    var isPlaying by remember { mutableStateOf(false) }
    var enabledMap by remember {
        mutableStateOf(
            mapOf(
                "radar" to true,
                "alerts" to false,
                "gibsIr" to false,
                "gibsImerg" to false,
                "gibsSnow" to false,
                "aurora" to false,
                "hazards" to false
            )
        )
    }

    LaunchedEffect(location.id, location.latitude, location.longitude, pageLoaded) {
        if (pageLoaded) {
            val safeName = location.displayName().replace("'", "\'")
            webView?.evaluateJavascript(
                "window.fwSetLocation(${location.latitude}, ${location.longitude}, '$safeName');",
                null
            )
        }
    }

    LaunchedEffect(isDarkTheme, pageLoaded) {
        if (pageLoaded) {
            webView?.evaluateJavascript("window.fwSetTheme($isDarkTheme);", null)
        }
    }

    Box(modifier = modifier.fillMaxSize()) {
        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { ctx ->
                WebView(ctx).apply {
                    settings.javaScriptEnabled = true
                    settings.domStorageEnabled = true
                    settings.cacheMode = WebSettings.LOAD_DEFAULT
                    settings.builtInZoomControls = false
                    addJavascriptInterface(
                        RadarJsBridge { label, count, idx, playing ->
                            post {
                                frameLabel = label
                                frameCount = count
                                frameIndex = idx
                                isPlaying = playing
                            }
                        },
                        "FairweatherBridge"
                    )
                    webViewClient = object : WebViewClient() {
                        override fun onPageFinished(view: WebView?, url: String?) {
                            pageLoaded = true
                        }
                    }
                    val darkFlag = if (isDarkTheme) "1" else "0"
                    loadUrl(
                        "file:///android_asset/radar_map.html?lat=${location.latitude}&lon=${location.longitude}&dark=$darkFlag"
                    )
                    webView = this
                }
            },
            onRelease = { view ->
                view.destroy()
            }
        )

        // Floating Overlay Chips at Top
        Row(
            modifier = Modifier
                .align(Alignment.TopStart)
                .fillMaxWidth()
                .horizontalScroll(rememberScrollState())
                .padding(horizontal = 12.dp, vertical = 10.dp),
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            OVERLAY_CHIPS.forEach { chip ->
                val selected = enabledMap[chip.key] == true
                FilterChip(
                    selected = selected,
                    onClick = {
                        val next = !selected
                        enabledMap = enabledMap + (chip.key to next)
                        webView?.evaluateJavascript("window.fwSetOverlay('${chip.key}', $next);", null)
                    },
                    label = { Text(chip.label, style = MaterialTheme.typography.labelMedium) },
                    colors = FilterChipDefaults.filterChipColors(
                        containerColor = MaterialTheme.colorScheme.surface.copy(alpha = 0.90f),
                        selectedContainerColor = MaterialTheme.colorScheme.primaryContainer.copy(alpha = 0.95f)
                    ),
                    border = FilterChipDefaults.filterChipBorder(
                        enabled = true,
                        selected = selected,
                        borderColor = MaterialTheme.colorScheme.outline.copy(alpha = 0.6f)
                    )
                )
            }
        }

        // Recenter FAB
        SmallFloatingActionButton(
            onClick = { webView?.evaluateJavascript("window.fwRecenter();", null) },
            containerColor = MaterialTheme.colorScheme.surface.copy(alpha = 0.92f),
            contentColor = MaterialTheme.colorScheme.primary,
            shape = CircleShape,
            modifier = Modifier
                .align(Alignment.BottomEnd)
                .padding(end = 14.dp, bottom = 86.dp)
        ) {
            Icon(Icons.Rounded.MyLocation, contentDescription = "Recenter map")
        }

        // Floating Radar Timeline Controls at Bottom
        Surface(
            modifier = Modifier
                .align(Alignment.BottomCenter)
                .fillMaxWidth()
                .padding(horizontal = 14.dp, vertical = 12.dp),
            shape = RoundedCornerShape(22.dp),
            color = MaterialTheme.colorScheme.surface.copy(alpha = 0.92f),
            border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline.copy(alpha = 0.6f)),
            tonalElevation = 4.dp
        ) {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 10.dp, vertical = 6.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(4.dp)
            ) {
                IconButton(
                    onClick = { webView?.evaluateJavascript("window.fwTogglePlay();", null) }
                ) {
                    Icon(
                        imageVector = if (isPlaying) Icons.Rounded.Pause else Icons.Rounded.PlayArrow,
                        contentDescription = if (isPlaying) "Pause radar" else "Play radar",
                        tint = MaterialTheme.colorScheme.primary
                    )
                }
                IconButton(
                    onClick = { webView?.evaluateJavascript("window.fwStepFrame(-1);", null) }
                ) {
                    Icon(Icons.Rounded.SkipPrevious, contentDescription = "Previous frame")
                }
                IconButton(
                    onClick = { webView?.evaluateJavascript("window.fwStepFrame(1);", null) }
                ) {
                    Icon(Icons.Rounded.SkipNext, contentDescription = "Next frame")
                }
                Column(modifier = Modifier.weight(1f).padding(start = 6.dp)) {
                    Text(
                        text = frameLabel.ifBlank { "RainViewer Radar" },
                        style = MaterialTheme.typography.labelMedium
                    )
                    if (frameCount > 1) {
                        LinearProgressIndicator(
                            progress = { (frameIndex + 1).toFloat() / frameCount.toFloat() },
                            modifier = Modifier
                                .fillMaxWidth()
                                .padding(top = 4.dp)
                                .height(4.dp)
                        )
                    }
                }
            }
        }
    }
}
