#include "mobile.h"
#include <jni.h>

extern "C" JNIEXPORT jstring JNICALL
Java_io_github_lord3nd3r_fairweather_data_RadarVolumes_station(JNIEnv* env, jobject, jdouble lat, jdouble lon) {
    return env->NewStringUTF(radar::nearestJson(lat,lon).c_str());
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_io_github_lord3nd3r_fairweather_data_RadarVolumes_decode(JNIEnv* env, jobject, jbyteArray scan,
                                                            jstring id, jint options) {
    const char* name=env->GetStringUTFChars(id,nullptr);
    if (!name) return nullptr;
    std::string site(name);
    env->ReleaseStringUTFChars(id,name);
    auto* bytes=env->GetByteArrayElements(scan,nullptr);
    if (!bytes) return nullptr;
    auto image=radar::png(reinterpret_cast<uint8_t*>(bytes),env->GetArrayLength(scan),site,options);
    env->ReleaseByteArrayElements(scan,bytes,JNI_ABORT);
    if (image.empty()) return nullptr;
    jbyteArray result=env->NewByteArray(jsize(image.size()));
    if (result) env->SetByteArrayRegion(result,0,jsize(image.size()),reinterpret_cast<const jbyte*>(image.data()));
    return result;
}
