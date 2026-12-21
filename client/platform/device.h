#ifndef NANOMMO_CLIENT_PLATFORM_DEVICE_H_
#define NANOMMO_CLIENT_PLATFORM_DEVICE_H_

#include <optional>

namespace nanommo {

/// asked is the page's ?touch=, and coarse a screen pointed at by finger.
bool TouchFrom(std::optional<bool> asked, bool coarse, bool touched);

/// Whether this screen is played by touch.
bool TouchScreen();

/// One on a computer or a page, and Android's screen density over 160.
float PixelsPerPoint();
void SetPixelsPerPoint(float pixels);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_DEVICE_H_
