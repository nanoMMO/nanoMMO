#ifndef NANOMMO_CLIENT_PORTS_ANDROID_ACTIVITY_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_ACTIVITY_H_

#include <string>

#include <jni.h>

struct android_app;

namespace nanommo::android {

/// raylib keeps it from android_main on.
android_app* App();

jobject Activity();

/// Where the app can write.
std::string DataFolder();

/// Attaches the thread to Java while it lives, as raylib detaches it.
class Java {
 public:
  Java();
  ~Java();

  Java(const Java&) = delete;
  Java& operator=(const Java&) = delete;

  JNIEnv* operator->() const { return env_; }

  /// The signature is as javap -s prints one.
  jmethodID Method(jobject object, const char* name,
                   const char* signature) const;

  jobject Get(jobject object, const char* name, const char* signature) const;

  jobject WindowsView() const;

  /// Forgets the exception too, as a call made with one waiting ends the app.
  bool Threw() const;

 private:
  JNIEnv* env_ = nullptr;
  // Whether this one attached the thread, and has to detach it.
  bool joined_ = false;
};

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_ACTIVITY_H_
