package io.github.lord3nd3r.fairweather

import android.graphics.BitmapFactory
import android.webkit.WebView
import androidx.compose.ui.test.junit4.createAndroidComposeRule
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.core.view.allViews
import androidx.test.platform.app.InstrumentationRegistry
import io.github.lord3nd3r.fairweather.data.RadarVolumes
import org.junit.Assert.*
import org.junit.Rule
import org.junit.Test
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

class RadarTest {
    @get:Rule val compose = createAndroidComposeRule<MainActivity>()

    @Test fun renderAllProducts() {
        val assets = InstrumentationRegistry.getInstrumentation().context.assets
        val scan = assets.open("scan.bin").use { it.readBytes() }
        assertTrue(RadarVolumes.station(30.25, -85.65).contains("KEVX"))
        assertNull(RadarVolumes.decode(scan, "KTLH", 0))
        for (product in 0..3) {
            val png = requireNotNull(RadarVolumes.decode(scan, "KEVX", product))
            val bitmap = BitmapFactory.decodeByteArray(png, 0, png.size)
            assertEquals(2048, bitmap.width)
            assertEquals(2048, bitmap.height)
            assertNotEquals(0, bitmap.getPixel(1024, 1024))
            assertEquals(0, bitmap.getPixel(0, 0))
            bitmap.recycle()
        }
    }

    private fun eval(script: String): String? {
        val latch = CountDownLatch(1)
        var result: String? = null
        InstrumentationRegistry.getInstrumentation().runOnMainSync {
            val view = compose.activity.window.decorView.allViews.filterIsInstance<WebView>().firstOrNull()
            if (view == null) latch.countDown()
            else view.evaluateJavascript(script) { result = it; latch.countDown() }
        }
        assertTrue(latch.await(5, TimeUnit.SECONDS))
        return result
    }

    @Test fun switchModesAndReopen() {
        repeat(2) {
            compose.onNodeWithText("Radar").performClick()
            compose.waitUntil(20000) { eval("typeof window.fwSetLocation === 'function'") == "true" }
            // Hold the external manifest so this test exercises the native
            // station bridge without downloading real volumes on every CI run.
            eval("""
                const original = window.fetch;
                window.fetch=(url,opts)=>String(url).includes('nexrad-level2') ?
                    new Promise(()=>{}) : original(url,opts);
                map.setView([30.25,-85.65],9,{animate:false}); true
            """)
            compose.waitUntil(10000) { eval("autoSite?.[0] === 'KEVX'") == "true" }
            eval("map.setView([30.4,-84.35],10,{animate:false}); true")
            compose.waitUntil(10000) { eval("autoSite?.[0] === 'KTLH'") == "true" }
            eval("map.setZoom(7,{animate:false}); true")
            compose.waitUntil(10000) { eval("autoSite === null") == "true" }
            assertEquals("true", eval("""
                document.querySelector('[data-mode=future]').click();
                document.getElementById('seek').max === '5'
            """))
            eval("fetch('/station?lat=30.25&lon=-85.65').then(r=>r.json()).then(s=>window.site=s[0]); true")
            compose.waitUntil(10000) { eval("window.site === 'KEVX'") == "true" }
            compose.onNodeWithText("Weather").performClick()
        }
    }
}
