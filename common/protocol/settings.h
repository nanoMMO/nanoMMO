#ifndef NANOMMO_COMMON_PROTOCOL_SETTINGS_H_
#define NANOMMO_COMMON_PROTOCOL_SETTINGS_H_

#include <cstdlib>
#include <string>

namespace nanommo {

inline std::string Setting(const char* name, const std::string& fallback) {
  const char* value = std::getenv(name);
  return value != nullptr ? value : fallback;
}

/// Environment variable, else the path in the source tree or working directory.
std::string FileSetting(const char* name, const std::string& path);

/// Release builds fall back to `released` in the working directory.
std::string FileSetting(const char* name, const std::string& path,
                        const std::string& released);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_SETTINGS_H_
