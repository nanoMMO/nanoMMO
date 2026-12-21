#ifndef NANOMMO_CLIENT_PORTS_ANDROID_INTENT_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_INTENT_H_

#include <optional>
#include <string>

namespace nanommo::android {

/// As in `am start --es host 10.0.2.2`, which sends one called host.
std::optional<std::string> StringExtra(const char* name);

/// As in `--ez offline true`, and false when there's none.
bool BooleanExtra(const char* name);

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_INTENT_H_
