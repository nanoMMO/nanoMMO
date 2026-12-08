#ifndef NANOMMO_CLIENT_ANDROID_ACTIVITY_H_
#define NANOMMO_CLIENT_ANDROID_ACTIVITY_H_

#include <string>

struct android_app;

namespace nanommo::android {

/// The app as the NDK's glue has it, with its activity, which raylib keeps
/// from android_main on.
android_app* App();

/// The folder Android gives the app to keep its own files in, where it can
/// write.
std::string DataFolder();

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_ANDROID_ACTIVITY_H_
