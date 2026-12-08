#include "client/android/activity.h"

#include <android_native_app_glue.h>

#include <string>

// raylib's, which its header leaves out.
extern "C" struct android_app* GetAndroidApp(void);

namespace nanommo::android {

android_app* App() { return GetAndroidApp(); }

std::string DataFolder() { return App()->activity->internalDataPath; }

}  // namespace nanommo::android
