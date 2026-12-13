#ifndef NANOMMO_COMMON_PROTOCOL_SETTINGS_H_
#define NANOMMO_COMMON_PROTOCOL_SETTINGS_H_

#include <cstdlib>
#include <string>

namespace nanommo {

inline std::string Setting(const char* name, const std::string& fallback) {
  const char* value = std::getenv(name);
  return value != nullptr ? value : fallback;
}

/// A file or folder a program reads, from setting name if set, else path in the
/// repository it was built from. Without the repository, as in Docker, path is
/// from the working folder, and neither returns the repository path.
std::string FileSetting(const char* name, const std::string& path);

/// The same for a file kept at path in the repository and at released beside a
/// release's programs, as the content is. The repository path wins where the
/// repository has it, and released, from the working folder, otherwise.
std::string FileSetting(const char* name, const std::string& path,
                        const std::string& released);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_SETTINGS_H_
