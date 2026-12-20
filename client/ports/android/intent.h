#ifndef NANOMMO_CLIENT_PORTS_ANDROID_INTENT_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_INTENT_H_

#include <optional>
#include <string>

namespace nanommo::android {

/// A string that came with the intent the activity was started by, as
/// `am start --es host 10.0.2.2` sends one called host, or none.
std::optional<std::string> StringExtra(const char* name);

/// A boolean that came with it, as `--ez offline true` sends, which is false
/// when there's none.
bool BooleanExtra(const char* name);

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_INTENT_H_
