# Fairweather Android ProGuard / R8 rules
-dontwarn okhttp3.**
-dontwarn okio.**
-keepattributes Signature,InnerClasses,EnclosingMethod
-keepclassmembers class io.github.lord3nd3r.fairweather.ui.screens.RadarJsBridge {
    @android.webkit.JavascriptInterface <methods>;
}
