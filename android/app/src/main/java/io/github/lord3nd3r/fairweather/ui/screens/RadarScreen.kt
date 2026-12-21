package io.github.lord3nd3r.fairweather.ui.screens

import android.annotation.SuppressLint
import android.net.Uri
import android.util.Log
import android.view.View
import android.view.ViewGroup
import android.webkit.ConsoleMessage
import android.webkit.JavascriptInterface
import android.webkit.WebChromeClient
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebSettings
import android.webkit.WebView
import android.webkit.WebViewClient
import android.webkit.WebResourceError
import android.net.http.SslError
import android.webkit.SslErrorHandler
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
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

/**
 * Serves bundled APK assets (radar_map.html, leaflet/leaflet.js, leaflet/leaflet.css, images)
 * from the genuine HTTPS origin https://appassets.androidplatform.net so the map page is not a
 * file:// origin and normal HTTPS tile/API requests work. No extra dependencies required.
 */
private object RadarAssetServer {
    const val HOST = "appassets.androidplatform.net"
    private const val PREFIX = "/assets/"

    fun pageUrl(lat: Double, lon: Double, countryCode: String, dark: Boolean): String {
        val cc = Uri.encode(countryCode.uppercase())
        return "https://$HOST/assets/radar_map.html?lat=$lat&lon=$lon&cc=$cc&dark=" + (if (dark) "1" else "0")
    }

    fun intercept(context: android.content.Context, request: WebResourceRequest): WebResourceResponse? {
        val url = request.url ?: return null
        if (!url.host.equals(HOST, ignoreCase = true)) return null
        if (!url.scheme.equals("https", ignoreCase = true)) return notFound()
        val path = url.path ?: return notFound()
        if (!path.startsWith(PREFIX)) return notFound()
        val assetPath = path.removePrefix(PREFIX)
        if (assetPath.isEmpty() || assetPath.contains("..")) return notFound()
        val mime = when (assetPath.substringAfterLast('.', "").lowercase()) {
            "html", "htm" -> "text/html"
            "css" -> "text/css"
            "js", "mjs" -> "application/javascript"
            "png" -> "image/png"
            "jpg", "jpeg" -> "image/jpeg"
            "svg" -> "image/svg+xml"
            "json" -> "application/json"
            else -> "application/octet-stream"
        }
        val encoding = if (mime.startsWith("image/")) null else "utf-8"
        return try {
            WebResourceResponse(mime, encoding, context.assets.open(assetPath))
        } catch (_: Exception) {
            notFound()
        }
    }

    private fun notFound(): WebResourceResponse =
        WebResourceResponse("text/plain", "utf-8", 404, "Not Found", emptyMap(), ByteArray(0).inputStream())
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
    refreshRequest: Int,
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

    LaunchedEffect(refreshRequest) {
        if (pageLoaded) webView?.evaluateJavascript("window.fwRefreshRadar();", null)
    }

    LaunchedEffect(location.id, location.latitude, location.longitude, pageLoaded) {
        if (pageLoaded) {
            // JSONObject.quote produces a safely escaped, double-quoted JS string literal.
            val quotedName = JSONObject.quote(location.displayName())
            val quotedCc = JSONObject.quote(location.countryCode)
            webView?.evaluateJavascript(
                "window.fwSetLocation(${location.latitude}, ${location.longitude}, $quotedName, $quotedCc);",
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
                object : WebView(ctx) {
                    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
                        super.onSizeChanged(w, h, oldw, oldh)
                        // Leaflet caches the container size; re-measure whenever the WebView is laid out.
                        if (w > 0 && h > 0 && (w != oldw || h != oldh)) {
                            evaluateJavascript("window.fwInvalidateSize && window.fwInvalidateSize();", null)
                        }
                    }
                }.apply {
                    // Compose AndroidView treats a missing LayoutParams as MATCH_PARENT, but set it
                    // explicitly so the WebView always fills the Radar tab.
                    layoutParams = ViewGroup.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT,
                        ViewGroup.LayoutParams.MATCH_PARENT
                    )
                    isVerticalScrollBarEnabled = false
                    isHorizontalScrollBarEnabled = false
                    setLayerType(View.LAYER_TYPE_HARDWARE, null)
                    setBackgroundColor(0xFF0D1422.toInt())
                    settings.javaScriptEnabled = true
                    settings.domStorageEnabled = true
                    settings.cacheMode = WebSettings.LOAD_DEFAULT
                    settings.builtInZoomControls = false
                    settings.loadsImagesAutomatically = true
                    // Native full-screen Leaflet page: no wide-viewport / overview scaling.
                    settings.useWideViewPort = false
                    settings.loadWithOverviewMode = false
                    settings.allowFileAccess = false
                    settings.allowContentAccess = false
                    webChromeClient = object : WebChromeClient() {
                        override fun onConsoleMessage(consoleMessage: ConsoleMessage): Boolean {
                            if (consoleMessage.messageLevel() == ConsoleMessage.MessageLevel.ERROR) {
                                Log.w("FairweatherRadar", "JS: " + consoleMessage.message())
                            }
                            return true
                        }
                    }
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
                        override fun shouldInterceptRequest(
                            view: WebView,
                            request: WebResourceRequest
                        ): WebResourceResponse? = RadarAssetServer.intercept(view.context, request)

                        override fun shouldOverrideUrlLoading(
                            view: WebView,
                            request: WebResourceRequest
                        ): Boolean {
                            // Keep navigation inside the bundled map page.
                            return request.url.host != RadarAssetServer.HOST
                        }

                        override fun onPageFinished(view: WebView?, url: String?) {
                            pageLoaded = true
                            view?.evaluateJavascript("window.fwInvalidateSize && window.fwInvalidateSize();", null)
                        }

                        override fun onReceivedError(
                            view: WebView,
                            request: WebResourceRequest,
                            error: WebResourceError
                        ) {
                            Log.w(
                                "FairweatherRadar",
                                "Load error " + error.errorCode + " for " + request.url.host + request.url.path +
                                    ": " + error.description
                            )
                        }

                        override fun onReceivedHttpError(
                            view: WebView,
                            request: WebResourceRequest,
                            errorResponse: WebResourceResponse
                        ) {
                            Log.w(
                                "FairweatherRadar",
                                "HTTP " + errorResponse.statusCode + " for " + request.url.host + request.url.path
                            )
                        }

                        override fun onReceivedSslError(
                            view: WebView,
                            handler: SslErrorHandler,
                            error: SslError
                        ) {
                            Log.w("FairweatherRadar", "SSL error " + error.primaryError + " for " + error.url)
                            super.onReceivedSslError(view, handler, error)
                        }
                    }
                    loadUrl(RadarAssetServer.pageUrl(location.latitude, location.longitude, location.countryCode, isDarkTheme))
                    webView = this
                }
            },
            // No update block: RadarScreen recomposes on every radar frame tick (~650 ms), and
            // sizing is handled by onPageFinished, onSizeChanged and ON_RESUME instead.
            onRelease = { view ->
                view.destroy()
            }
        )

    // Refresh radar frames and fix sizing whenever the app returns to the foreground.
    val lifecycleOwner = LocalLifecycleOwner.current
    DisposableEffect(lifecycleOwner) {
        var paused = false
        val observer = LifecycleEventObserver { _, event ->
            when (event) {
                Lifecycle.Event.ON_RESUME -> {
                    webView?.onResume()
                    if (paused && pageLoaded) {
                        webView?.evaluateJavascript(
                            "window.fwInvalidateSize && window.fwInvalidateSize();" +
                                "window.fwRefreshRadar && window.fwRefreshRadar();",
                            null
                        )
                    }
                }
                Lifecycle.Event.ON_PAUSE -> {
                    paused = true
                    webView?.onPause()
                }
                else -> {}
            }
        }
        lifecycleOwner.lifecycle.addObserver(observer)
        onDispose { lifecycleOwner.lifecycle.removeObserver(observer) }
    }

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
                    enabled = pageLoaded,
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
                    enabled = pageLoaded,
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
                    enabled = frameCount > 0,
                    onClick = { webView?.evaluateJavascript("window.fwTogglePlay();", null) }
                ) {
                    Icon(
                        imageVector = if (isPlaying) Icons.Rounded.Pause else Icons.Rounded.PlayArrow,
                        contentDescription = if (isPlaying) "Pause radar" else "Play radar",
                        tint = MaterialTheme.colorScheme.primary
                    )
                }
                IconButton(
                    enabled = frameCount > 1,
                    onClick = { webView?.evaluateJavascript("window.fwStepFrame(-1);", null) }
                ) {
                    Icon(Icons.Rounded.SkipPrevious, contentDescription = "Previous frame")
                }
                IconButton(
                    enabled = frameCount > 1,
                    onClick = { webView?.evaluateJavascript("window.fwStepFrame(1);", null) }
                ) {
                    Icon(Icons.Rounded.SkipNext, contentDescription = "Next frame")
                }
                Column(modifier = Modifier.weight(1f).padding(start = 6.dp)) {
                    Text(
                        text = frameLabel.ifBlank { "Radar" },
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
