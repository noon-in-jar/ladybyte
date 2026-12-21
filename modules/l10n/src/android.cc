#include <jni.h>
#include <mutex>

#include "native.h"

namespace {
  std::mutex mutex;
  JavaVM* vm{};
  jobject provider{};
  jmethodID lookup{};

  struct Attachment {
      JNIEnv* env{};
      bool attached = false;

      Attachment() {
        if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_EDETACHED) {
          if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
            throw std::runtime_error("JNI attach failed");
          }
          attached = true;
        }
        if (!env) {
          throw std::runtime_error("JNI unavailable");
        }
      }

      ~Attachment() {
        if (attached) {
          vm->DetachCurrentThread();
        }
      }
  };

  void check(JNIEnv* env) {
    if (env->ExceptionCheck()) {
      env->ExceptionClear();
      throw std::runtime_error("Android resource lookup failed");
    }
  }
}  // namespace

extern "C" JNIEXPORT void JNICALL Java_org_ladybyte_Translations_connect(JNIEnv* env,
  jclass cls,
  jobject instance) {
  std::lock_guard lock(mutex);
  if (env->GetJavaVM(&vm) != JNI_OK) {
    return;
  }
  auto method = env->GetMethodID(cls, "lookup", "(Ljava/lang/String;Ljava/lang/String;)[B");
  if (!method) {
    return;
  }
  auto replacement = instance ? env->NewGlobalRef(instance) : nullptr;
  if (instance && !replacement) {
    return;
  }
  if (provider) {
    env->DeleteGlobalRef(provider);
  }
  provider = replacement;
  lookup = method;
}

namespace ladybyte::l10n::detail {
  Catalog nativeCatalog(std::string, Locale locale, std::filesystem::path) {
    return [locale](const Request& r) -> std::optional<std::string> {
      if (!r.plural.empty()) {
        return {};
      }
      std::lock_guard lock(mutex);
      if (!provider) {
        throw std::runtime_error("Call Translations.connect first");
      }
      Attachment thread;
      auto env = thread.env;
      if (env->PushLocalFrame(4) < 0) {
        check(env);
        throw std::runtime_error("JNI local frame failed");
      }
      struct Frame {
          JNIEnv* env;
          ~Frame() {
            env->PopLocalFrame(nullptr);
          }
      } frame{env};
      auto tag = env->NewStringUTF(locale.tag().c_str());
      check(env);
      auto name = env->NewStringUTF(key(r).c_str());
      check(env);
      auto bytes = static_cast<jbyteArray>(env->CallObjectMethod(provider, lookup, tag, name));
      check(env);
      if (!bytes) {
        return {};
      }
      std::string out(env->GetArrayLength(bytes), '\0');
      env->GetByteArrayRegion(bytes, 0, out.size(), reinterpret_cast<jbyte*>(out.data()));
      check(env);
      return out;
    };
  }
}  // namespace ladybyte::l10n::detail
