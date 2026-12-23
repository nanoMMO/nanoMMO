#include "client/ports/android/activity.h"

#include <string>

#include <android_native_app_glue.h>
#include <jni.h>

// Defined by raylib, but not declared in raylib.h.
extern "C" struct android_app* GetAndroidApp(void);

namespace nanommo::android {

namespace {

// Local references per object.
constexpr jint kReferences = 32;

}  // namespace

android_app* App() { return GetAndroidApp(); }

// The NDK names it clazz, but it holds the activity instance.
jobject Activity() { return App()->activity->clazz; }

std::string DataFolder() { return App()->activity->internalDataPath; }

Java::Java() {
  JavaVM* java = App()->activity->vm;
  if (java->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_6) !=
      JNI_OK) {
    java->AttachCurrentThread(&env_, nullptr);
    joined_ = true;
  }
  env_->PushLocalFrame(kReferences);
}

Java::~Java() {
  env_->PopLocalFrame(nullptr);
  if (joined_) {
    App()->activity->vm->DetachCurrentThread();
  }
}

jmethodID Java::Method(jobject object, const char* name,
                       const char* signature) const {
  return env_->GetMethodID(env_->GetObjectClass(object), name, signature);
}

jobject Java::Get(jobject object, const char* name,
                  const char* signature) const {
  return env_->CallObjectMethod(object, Method(object, name, signature));
}

jobject Java::WindowsView() const {
  const jobject window =
      Get(Activity(), "getWindow", "()Landroid/view/Window;");
  return Get(window, "getDecorView", "()Landroid/view/View;");
}

bool Java::Threw() const {
  if (!env_->ExceptionCheck()) {
    return false;
  }
  env_->ExceptionClear();
  return true;
}

}  // namespace nanommo::android
