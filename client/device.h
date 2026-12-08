#ifndef NANOMMO_CLIENT_DEVICE_H_
#define NANOMMO_CLIENT_DEVICE_H_

#include <optional>

namespace nanommo {

/// Whether to play by touch. A page's address can ask for it with ?touch=1, or
/// turn it off with ?touch=0, and otherwise it's on for a screen whose pointer
/// is a finger, or once a finger has touched it, as on a laptop with a
/// touchscreen.
bool TouchFrom(std::optional<bool> asked, bool coarse, bool touched);

/// Whether this screen is played by touch, with the touch controls and a
/// phone's layout. A computer's isn't, a page's is as TouchFrom says, and an
/// Android app's is.
bool TouchScreen();

/// How many of the screen's pixels a point takes. The client lays out in
/// points, which a computer's window and a page's canvas are measured in, so
/// there it's one. On Android raylib measures in the screen's pixels, and the
/// window sets this to the screen's density, 2.625 on a 420 dpi phone, so that
/// a thumb's button is as big in the hand on each phone.
float PixelsPerPoint();
void SetPixelsPerPoint(float pixels);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_DEVICE_H_
