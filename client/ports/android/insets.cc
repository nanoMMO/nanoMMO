#include "client/ports/android/insets.h"

#include <jni.h>

#include <algorithm>

#include "client/ports/android/activity.h"

namespace nanommo::android {

namespace {

int Pixels(const Java& java, jobject object, const char* name) {
  return java->CallIntMethod(object, java.Method(object, name, "()I"));
}

// A bar that's showing on one side. The system's insets count the keyboard
// too while it's up, which the HUD stays under, and the stable ones count a
// bar that's hidden, such as the status bar, so it's the lesser of the two.
float Bar(const Java& java, jobject insets, const char* system,
          const char* stable) {
  return static_cast<float>(
      std::min(Pixels(java, insets, system), Pixels(java, insets, stable)));
}

// The same side of the camera's cutout, or 0 without one.
float Cutout(const Java& java, jobject cutout, const char* side) {
  return cutout != nullptr ? static_cast<float>(Pixels(java, cutout, side))
                           : 0.0f;
}

}  // namespace

SafeArea Insets() {
  const Java java;
  // None until the window is on the screen.
  const jobject insets = java.Get(java.WindowsView(), "getRootWindowInsets",
                                  "()Landroid/view/WindowInsets;");
  if (java.Threw() || insets == nullptr) {
    return {};
  }
  // The bars, such as the one a swipe goes home from, and the cutout, which is
  // on the side the phone is turned to.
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
