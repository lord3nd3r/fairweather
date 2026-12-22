package io.github.lord3nd3r.fairweather.ui.screens

import android.annotation.SuppressLint
import android.net.Uri
import android.util.Log
import android.view.ViewGroup
import android.webkit.ConsoleMessage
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
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import io.github.lord3nd3r.fairweather.data.RadarVolumes
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.viewinterop.AndroidView
import io.github.lord3nd3r.fairweather.model.SavedLocation
import org.json.JSONObject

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
        if (path == "/station") {
            val lat = url.getQueryParameter("lat")?.toDoubleOrNull() ?: return notFound()
            val lon = url.getQueryParameter("lon")?.toDoubleOrNull() ?: return notFound()
            return WebResourceResponse("application/json", "utf-8", RadarVolumes.station(lat, lon).byteInputStream())
        }
        if (path.startsWith("/volume/")) {
            val image = runCatching { RadarVolumes.image(context, url) }.getOrNull() ?: return notFound()
            return WebResourceResponse("image/png", null, image.inputStream())
        }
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
                        webView?.evaluateJavascript("window.fwPause && window.fwPause()", null)
                        webView?.onPause()
                    }
                    else -> {}
                }
            }
            lifecycleOwner.lifecycle.addObserver(observer)
            onDispose { lifecycleOwner.lifecycle.removeObserver(observer) }
        }
    }
}
