#ifndef NANOMMO_COMMON_PROTOCOL_SETTINGS_H_
#define NANOMMO_COMMON_PROTOCOL_SETTINGS_H_

#include <cstdlib>
#include <string>

namespace nanommo {

inline std::string Setting(const char* name, const std::string& fallback) {
  const char* value = std::getenv(name);
  return value != nullptr ? value : fallback;
}

/// The setting's file, or path in the repository, or in the working folder.
std::string FileSetting(const char* name, const std::string& path);

/// Falls back to `released`, in the working folder, without the repository.
std::string FileSetting(const char* name, const std::string& path,
                        const std::string& released);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_SETTINGS_H_
