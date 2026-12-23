#ifndef NANOMMO_CLIENT_PORTS_ANDROID_INTENT_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_INTENT_H_

#include <optional>
#include <string>

namespace nanommo::android {

/// `am start --es NAME VALUE`. nullopt if unset.
std::optional<std::string> StringExtra(const char* name);

/// `am start --ez NAME true`. false if unset.
bool BooleanExtra(const char* name);

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_INTENT_H_
