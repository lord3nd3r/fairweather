# Fairweather Android ProGuard / R8 rules
-dontwarn okhttp3.**
-dontwarn okio.**
-keepattributes Signature,InnerClasses,EnclosingMethod

# Keep the radar WebView JS bridge and its @JavascriptInterface annotation in R8 release builds.
-keepattributes *Annotation*,JavascriptInterface
-keep class io.github.lord3nd3r.fairweather.ui.screens.RadarJsBridge { *; }
-keepclassmembers class * {
    @android.webkit.JavascriptInterface <methods>;
}
