#ifndef NANOMMO_CLIENT_SAFE_AREA_H_
#define NANOMMO_CLIENT_SAFE_AREA_H_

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

/// The screen's safe area as it is now. In a page, it's the CSS
/// env(safe-area-inset-*) of a probe the page keeps, read at the start and
/// each time the screen changes size, as when a phone turns. On Android it's
/// the window's insets, the system's bars and the camera's cutout. On a
/// computer it's zero.
SafeArea ScreenSafeArea();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SAFE_AREA_H_
