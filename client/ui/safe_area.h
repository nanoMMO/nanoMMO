#ifndef NANOMMO_CLIENT_UI_SAFE_AREA_H_
#define NANOMMO_CLIENT_UI_SAFE_AREA_H_

namespace nanommo {

/// Insets for the notch and rounded corners. Points in a
/// browser, pixels on Android.
struct SafeArea {
  float left = 0.0f;
  float top = 0.0f;
  float right = 0.0f;
  float bottom = 0.0f;
};

/// Zero on a computer.
SafeArea ScreenSafeArea();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SAFE_AREA_H_
