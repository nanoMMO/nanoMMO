#ifndef NANOMMO_CLIENT_PORTS_ANDROID_ACTIVITY_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_ACTIVITY_H_

#include <string>

#include <jni.h>

struct android_app;

namespace nanommo::android {

/// The android_app that raylib's android_main received.
android_app* App();

jobject Activity();

std::string DataFolder();

/// JNI environment. Keeps the current thread attached while it lives.
class Java {
 public:
  Java();
  ~Java();

  Java(const Java&) = delete;
  Java& operator=(const Java&) = delete;

  JNIEnv* operator->() const { return env_; }

  /// signature in JNI form, as printed by `javap -s`.
  jmethodID Method(jobject object, const char* name,
                   const char* signature) const;

  jobject Get(jobject object, const char* name, const char* signature) const;

  jobject WindowsView() const;

  /// Returns true and clears the exception if one is pending. A JNI call with a
  /// pending exception aborts the app.
  bool Threw() const;

 private:
  JNIEnv* env_ = nullptr;
  bool joined_ = false;
};

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_ACTIVITY_H_
