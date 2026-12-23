#ifndef NANOMMO_CLIENT_PORTS_ANDROID_INSETS_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_INSETS_H_

#include "client/ui/safe_area.h"

namespace nanommo::android {

/// Pixels covered by the system bars and the display cutout.
SafeArea Insets();

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_INSETS_H_
