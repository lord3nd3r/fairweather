package io.github.lord3nd3r.fairweather.data

import android.content.Context
import android.net.Uri
import android.util.LruCache
import okhttp3.Cache
import okhttp3.OkHttpClient
import okhttp3.Request
import java.io.File
import java.util.concurrent.TimeUnit

/** Called by WebView's background resource thread. No credentials or arbitrary URLs. */
object RadarVolumes {
    init { System.loadLibrary("fwradar") }

    external fun station(lat: Double, lon: Double): String
    external fun decode(scan: ByteArray, id: String, options: Int): ByteArray?

    private val volume = Regex("""(\d{4})/(\d{2})/(\d{2})/([A-Z0-9]{4})/\4\1\2\3_\d{6}_V06""")
    private val images = object : LruCache<String, ByteArray>(12 * 1024 * 1024) {
        override fun sizeOf(key: String, value: ByteArray) = value.size
    }
    private var client: OkHttpClient? = null

    // Serialize native work to bound peak memory during a fast scrub.
    @Synchronized
    fun image(context: Context, uri: Uri): ByteArray? {
        val key = uri.path?.removePrefix("/volume/") ?: return null
        val site = volume.matchEntire(key)?.groupValues?.get(4) ?: return null
        val options = uri.getQueryParameter("options")?.toIntOrNull()?.takeIf { it in 0..31 } ?: return null
        val cacheKey = "$key.$options"
        images.get(cacheKey)?.let { return it }
        val http = client ?: OkHttpClient.Builder()
            .cache(Cache(File(context.cacheDir, "radar-volumes"), 128L * 1024 * 1024))
            .addNetworkInterceptor { chain ->
                val response = chain.proceed(chain.request())
                if (response.code == 200) response.newBuilder()
                    .header("Cache-Control", "public, max-age=86400").build() else response
            }
            .callTimeout(30, TimeUnit.SECONDS)
            .build().also { client = it }
        val request = Request.Builder().url("https://unidata-nexrad-level2.s3.amazonaws.com/$key").build()
        val data = http.newCall(request).execute().use { response ->
            val body = response.body ?: return null
            val limit = 32L * 1024 * 1024
            if (!response.isSuccessful || body.contentLength() > limit || body.source().request(limit + 1)) return null
            body.bytes()
        }
        return decode(data, site, options)?.also { images.put(cacheKey, it) }
    }
}
