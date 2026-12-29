#include <ladybyte/application/splash.h>
#include <SDL3/SDL_system.h>
#include <jni.h>

namespace ladybyte::application::detail {
  namespace {
    class AndroidSplash final : public NativeStartupSurface {
      JNIEnv* env_{};
      jobject activity_{};
      jmethodID report_{},finish_{};
    public:
      AndroidSplash(JNIEnv* env,jobject activity,jmethodID report,jmethodID finish)
        :env_(env),activity_(activity),report_(report),finish_(finish){}
      ~AndroidSplash() override {
        if(activity_) {
          env_->CallVoidMethod(activity_,finish_);
          if(env_->ExceptionCheck())env_->ExceptionClear();
          env_->DeleteGlobalRef(activity_);
        }
      }
      void report(const startup::Update& value) override {
        auto bytes=env_->NewByteArray(jsize(value.message.size()));
        if(!bytes){env_->ExceptionClear();return;}
        env_->SetByteArrayRegion(bytes,0,jsize(value.message.size()),
          reinterpret_cast<const jbyte*>(value.message.data()));
        env_->CallVoidMethod(activity_,report_,value.fraction.value_or(-1),bytes);
        env_->DeleteLocalRef(bytes);
        if(env_->ExceptionCheck())env_->ExceptionClear();
      }
    };
  }
  std::unique_ptr<NativeStartupSurface> platformStartupSurface(const SplashOptions&) {
    auto* env=static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if(!env)return {};
    auto activity=static_cast<jobject>(SDL_GetAndroidActivity());
    if(!activity)return {};
    auto klass=env->GetObjectClass(activity);
    auto start=klass?env->GetMethodID(klass,"startLadybyteSplash","()Z"):nullptr;
    auto report=start?env->GetMethodID(klass,"reportLadybyteSplash","(D[B)V"):nullptr;
    auto finish=report?env->GetMethodID(klass,"finishLadybyteSplash","()V"):nullptr;
    if(klass)env->DeleteLocalRef(klass);
    if(env->ExceptionCheck()||!start||!report||!finish) {
      env->ExceptionClear();env->DeleteLocalRef(activity);return {};
    }
    auto global=env->NewGlobalRef(activity);
    env->DeleteLocalRef(activity);
    if(!global){env->ExceptionClear();return {};}
    const bool started=env->CallBooleanMethod(global,start);
    if(env->ExceptionCheck()||!started) {
      env->ExceptionClear();env->DeleteGlobalRef(global);return {};
    }
    return std::make_unique<AndroidSplash>(env,global,report,finish);
  }
}
