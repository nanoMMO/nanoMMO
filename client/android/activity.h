#ifndef NANOMMO_CLIENT_ANDROID_ACTIVITY_H_
#define NANOMMO_CLIENT_ANDROID_ACTIVITY_H_

#include <jni.h>

#include <string>

struct android_app;

namespace nanommo::android {

/// The app as the NDK's glue has it, with its activity, which raylib keeps
/// from android_main on.
android_app* App();

/// The activity's Java object, for calls on it.
jobject Activity();

/// The folder Android gives the app to keep its own files in, where it can
/// write.
std::string DataFolder();

/// Calls into Java from the game's thread, which is a thread of the NDK's
/// and joins Java's threads for as long as one of these lives, leaving after.
/// It doesn't stay, as raylib joins and leaves around calls of its own, and
/// would take a thread that stayed out with it. An object that a call returns
/// is a reference that Java frees when the call it's made in returns to Java,
/// which the game's thread doesn't do, and that's why a Java makes a frame
/// for them and frees them as it goes.
class Java {
 public:
  Java();
  ~Java();

  Java(const Java&) = delete;
  Java& operator=(const Java&) = delete;

  JNIEnv* operator->() const { return env_; }

  /// A method of the object's class, by its name and its signature, as javap -s
  /// prints one.
  jmethodID Method(jobject object, const char* name,
                   const char* signature) const;

  /// What a method without arguments that returns an object returns.
  jobject Get(jobject object, const char* name, const char* signature) const;

  /// The top view of the activity's window.
  jobject WindowsView() const;

  /// Whether the last call threw, which it forgets, as a call made with an
  /// exception waiting ends the app.
  bool Threw() const;

 private:
  JNIEnv* env_ = nullptr;
  // Whether this one joined the thread to Java's, and so leaves.
  bool joined_ = false;
};

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_ANDROID_ACTIVITY_H_
