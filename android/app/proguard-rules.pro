# Fairweather Android ProGuard / R8 rules
-dontwarn okhttp3.**
-dontwarn okio.**
-keepattributes Signature,InnerClasses,EnclosingMethod

-keep class io.github.lord3nd3r.fairweather.data.RadarVolumes { *; }
