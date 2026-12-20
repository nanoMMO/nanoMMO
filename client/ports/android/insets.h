#ifndef NANOMMO_CLIENT_PORTS_ANDROID_INSETS_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_INSETS_H_

#include "client/ui/safe_area.h"

namespace nanommo::android {

/// How far in from each edge of the window the system's bars and the screen's
/// cutout come, in pixels, as Android's WindowInsets has them now. The game
/// draws under them, and the HUD keeps clear.
SafeArea Insets();

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_INSETS_H_
