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
  css::MediaInputCapabilities readNativeInputCapabilities() noexcept {
    auto* env=static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env || env->ExceptionCheck()) return {};
    if (env->PushLocalFrame(12)<0) {
      if (env->ExceptionCheck()) env->ExceptionClear();
      return {};
    }
    struct LocalFrame {
      JNIEnv* env;
      ~LocalFrame() {
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->PopLocalFrame(nullptr);
      }
    } frame{env};

    auto cls=env->FindClass("android/view/InputDevice");
    if (!cls || env->ExceptionCheck()) return {};
    auto idsMethod=env->GetStaticMethodID(cls,"getDeviceIds","()[I");
    if (!idsMethod || env->ExceptionCheck()) return {};
    auto deviceMethod=env->GetStaticMethodID(cls,"getDevice","(I)Landroid/view/InputDevice;");
    if (!deviceMethod || env->ExceptionCheck()) return {};
    auto sourcesMethod=env->GetMethodID(cls,"getSources","()I");
    if (!sourcesMethod || env->ExceptionCheck()) return {};
    auto virtualMethod=env->GetMethodID(cls,"isVirtual","()Z");
    if (!virtualMethod || env->ExceptionCheck()) return {};
    // isEnabled is available from API 27; Ladybyte supports API 28+.
    auto enabledMethod=env->GetMethodID(cls,"isEnabled","()Z");
    if (!enabledMethod || env->ExceptionCheck()) return {};
    auto ids=static_cast<jintArray>(env->CallStaticObjectMethod(cls,idsMethod));
    if (!ids || env->ExceptionCheck()) return {};
    const jsize count=env->GetArrayLength(ids);
    if (env->ExceptionCheck()) return {};

    AndroidDeviceFacts facts;
    for (jsize i=0;i<count;++i) {
      jint id{};
      env->GetIntArrayRegion(ids,i,1,&id);
      if (env->ExceptionCheck()) {facts.partial=true;break;}
      auto device=env->CallStaticObjectMethod(cls,deviceMethod,id);
      if (env->ExceptionCheck()) {facts.partial=true;break;}
      if (!device) {facts.partial=true;continue;} // removed during enumeration
      const auto virtualDevice=env->CallBooleanMethod(device,virtualMethod);
      if (env->ExceptionCheck()) {facts.partial=true;break;}
      const auto enabled=env->CallBooleanMethod(device,enabledMethod);
      if (env->ExceptionCheck()) {facts.partial=true;break;}
      const auto sources=env->CallIntMethod(device,sourcesMethod);
      if (env->ExceptionCheck()) {facts.partial=true;break;}
      facts.observe(static_cast<std::uint32_t>(sources),virtualDevice==JNI_TRUE,enabled==JNI_TRUE);
      env->DeleteLocalRef(device);
    }
    // A partial inventory still proves positive observations; negative
    // assertions stay unknown until a subsequent complete read.
    return facts.capabilities();
  }

  css::MediaAccessibilityPreferences readNativeAccessibilityPreferences() noexcept {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env || env->ExceptionCheck()) return {};
    if (env->PushLocalFrame(12) < 0) {
      if (env->ExceptionCheck()) env->ExceptionClear();
      return {};
    }
    struct LocalFrame {
      JNIEnv* env;
      ~LocalFrame() {
        if (env->ExceptionCheck()) env->ExceptionClear();
        env->PopLocalFrame(nullptr);
      }
    } frame{env};

    // UiModeManager.getContrast() was introduced in API 34. Older
    // devices remain supported; don't infer contrast from text settings.
    auto version = env->FindClass("android/os/Build$VERSION");
    if (!version || env->ExceptionCheck()) return {};
    auto sdk = env->GetStaticFieldID(version, "SDK_INT", "I");
    if (!sdk || env->ExceptionCheck()) return {};
    auto api = env->GetStaticIntField(version, sdk);
    if (env->ExceptionCheck() || api < 34) return {};

    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!activity || env->ExceptionCheck()) return {};
    auto activityClass = env->GetObjectClass(activity);
    if (!activityClass || env->ExceptionCheck()) return {};
    auto getService = env->GetMethodID(activityClass, "getSystemService",
      "(Ljava/lang/String;)Ljava/lang/Object;");
    if (!getService || env->ExceptionCheck()) return {};
    auto name = env->NewStringUTF("uimode");
    if (!name || env->ExceptionCheck()) return {};
    auto service = env->CallObjectMethod(activity, getService, name);
    if (!service || env->ExceptionCheck()) return {};
    auto serviceClass = env->FindClass("android/app/UiModeManager");
    if (!serviceClass || env->ExceptionCheck()) return {};
    if (!env->IsInstanceOf(service, serviceClass) || env->ExceptionCheck()) return {};
    auto getContrast = env->GetMethodID(serviceClass, "getContrast", "()F");
    if (!getContrast || env->ExceptionCheck()) return {};
    auto level = env->CallFloatMethod(service, getContrast);
    if (env->ExceptionCheck()) return {};
    // Android has no equivalent public global transparency preference.
    css::MediaAccessibilityPreferences out;
    out.contrast = androidContrast(level);
    return out;
  }
  void resetNativeHostMedia() noexcept {}
}
