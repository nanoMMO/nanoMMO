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
/// phone's layout. A computer's isn't, and a page's is as TouchFrom says.
bool TouchScreen();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_DEVICE_H_
