#ifndef NANOMMO_CLIENT_PORTS_ANDROID_INSETS_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_INSETS_H_

#include "client/ui/safe_area.h"

namespace nanommo::android {

/// In pixels, in to the system's bars and the camera's cutout.
SafeArea Insets();

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_INSETS_H_
