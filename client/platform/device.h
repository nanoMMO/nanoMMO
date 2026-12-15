#ifndef NANOMMO_CLIENT_PLATFORM_DEVICE_H_
#define NANOMMO_CLIENT_PLATFORM_DEVICE_H_

#include <optional>

namespace nanommo {

/// Whether to play by touch, from ?touch=1 or ?touch=0 in the page address,
/// otherwise on for a screen whose pointer is a finger or once a finger has
/// touched it, as on a touchscreen laptop.
bool TouchFrom(std::optional<bool> asked, bool coarse, bool touched);

/// Whether this screen is played by touch, with the touch controls and a
/// phone's layout. A computer's isn't, a page's is as TouchFrom says, and an
/// Android app's is.
bool TouchScreen();

/// Screen pixels per point, one on a computer or page, where layout is in
/// points. On Android raylib measures pixels and this is the density, 2.625 at
/// 420 dpi, keeping buttons one size in the hand across phones.
float PixelsPerPoint();
void SetPixelsPerPoint(float pixels);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_DEVICE_H_
