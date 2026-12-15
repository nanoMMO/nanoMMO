#ifndef NANOMMO_CLIENT_UI_SAFE_AREA_H_
#define NANOMMO_CLIENT_UI_SAFE_AREA_H_

namespace nanommo {

/// How far in from each edge of the screen the HUD keeps, in points, clear of
/// a phone's notch, its rounded corners and its home bar. The world draws
/// under them. On Android it's in pixels, as the screen is.
struct SafeArea {
  float left = 0.0f;
  float top = 0.0f;
  float right = 0.0f;
  float bottom = 0.0f;
};

/// The screen's current safe area, from a page probe's CSS
/// env(safe-area-inset-*), read at the start and on resize, from the window
/// insets for bars and the camera cutout on Android, and zero on a computer.
SafeArea ScreenSafeArea();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SAFE_AREA_H_
