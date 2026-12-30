#include "host_media.h"

#include <SDL3/SDL_system.h>
#include <jni.h>
#include <cmath>

namespace ladybyte::application::detail {
  std::optional<bool> readNativeReducedMotion() noexcept {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env || env->ExceptionCheck()) return {};
    if (env->PushLocalFrame(8) < 0) {
      if (env->ExceptionCheck()) env->ExceptionClear();
      return {};
    }
    // All JNI locals (including SDL's Activity reference) belong to this
    // frame. Clear only exceptions raised by this optional preference read.
    struct LocalFrame {
      JNIEnv* env;
      ~LocalFrame() {
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->PopLocalFrame(nullptr);
      }
    } frame{env};

    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!activity || env->ExceptionCheck()) return {};
    auto activityClass = env->GetObjectClass(activity);
    if (!activityClass || env->ExceptionCheck()) return {};
    auto resolverMethod = env->GetMethodID(activityClass, "getContentResolver",
      "()Landroid/content/ContentResolver;");
    if (!resolverMethod || env->ExceptionCheck()) return {};
    auto resolver = env->CallObjectMethod(activity, resolverMethod);
    if (!resolver || env->ExceptionCheck()) return {};
    auto settings = env->FindClass("android/provider/Settings$Global");
    if (!settings || env->ExceptionCheck()) return {};
    auto getFloat = env->GetStaticMethodID(settings, "getFloat",
      "(Landroid/content/ContentResolver;Ljava/lang/String;F)F");
    if (!getFloat || env->ExceptionCheck()) return {};
    auto key = env->NewStringUTF("animator_duration_scale");
    if (!key || env->ExceptionCheck()) return {};
    // Chromium's Android media preference uses the user's animator duration
    // scale, not a transient battery-saver animation state. The setting's
    // documented default is 1.0 (also used by Chromium); an unavailable
    // resolver or failed JNI call still returns unknown.
    auto scale = env->CallStaticFloatMethod(settings, getFloat, resolver, key, jfloat{1.f});
    if (env->ExceptionCheck() || !std::isfinite(scale) || scale < 0.f) return {};
    return scale == 0.f;
  }
  void resetNativeHostMedia() noexcept {}
}
