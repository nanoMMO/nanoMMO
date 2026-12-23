#include "client/ports/android/insets.h"

#include <algorithm>

#include <jni.h>

#include "client/ports/android/activity.h"

namespace nanommo::android {

namespace {

int Pixels(const Java& java, jobject object, const char* name) {
  return java->CallIntMethod(object, java.Method(object, name, "()I"));
}

// Minimum of both, since the system inset includes the keyboard and
// the stable one hidden bars.
float Bar(const Java& java, jobject insets, const char* system,
          const char* stable) {
  return static_cast<float>(
      std::min(Pixels(java, insets, system), Pixels(java, insets, stable)));
}

float Cutout(const Java& java, jobject cutout, const char* side) {
  return cutout != nullptr ? static_cast<float>(Pixels(java, cutout, side))
                           : 0.0f;
}

}  // namespace

SafeArea Insets() {
  const Java java;
  // null until the window is attached.
  const jobject insets = java.Get(java.WindowsView(), "getRootWindowInsets",
                                  "()Landroid/view/WindowInsets;");
  if (java.Threw() || insets == nullptr) {
    return {};
  }
  const jobject cutout =
      java.Get(insets, "getDisplayCutout", "()Landroid/view/DisplayCutout;");
  return {
      .left = std::max(
          Bar(java, insets, "getSystemWindowInsetLeft", "getStableInsetLeft"),
          Cutout(java, cutout, "getSafeInsetLeft")),
      .top = std::max(
          Bar(java, insets, "getSystemWindowInsetTop", "getStableInsetTop"),
          Cutout(java, cutout, "getSafeInsetTop")),
      .right = std::max(
          Bar(java, insets, "getSystemWindowInsetRight", "getStableInsetRight"),
          Cutout(java, cutout, "getSafeInsetRight")),
      .bottom = std::max(Bar(java, insets, "getSystemWindowInsetBottom",
                             "getStableInsetBottom"),
                         Cutout(java, cutout, "getSafeInsetBottom")),
  };
}

}  // namespace nanommo::android
