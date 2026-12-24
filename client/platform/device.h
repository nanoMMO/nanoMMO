#ifndef NANOMMO_CLIENT_PLATFORM_DEVICE_H_
#define NANOMMO_CLIENT_PLATFORM_DEVICE_H_

#include <optional>

namespace nanommo {

/// asked is the page's ?touch= parameter, coarse the result of the media query
/// (pointer: coarse).
bool TouchFrom(std::optional<bool> asked, bool coarse, bool touched);

bool TouchScreen();

/// Android's display density over 160 dpi, 1 elsewhere.
float PixelsPerPoint();

/// In a browser, where the newest client is a reload away.
bool OnThePage();

/// Reloads the page, or opens the downloads outside a browser.
void GetNewestClient();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_DEVICE_H_
