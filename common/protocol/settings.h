#ifndef NANOMMO_COMMON_PROTOCOL_SETTINGS_H_
#define NANOMMO_COMMON_PROTOCOL_SETTINGS_H_

#include <cstdlib>
#include <string>

namespace nanommo {

inline std::string Setting(const char* name, const std::string& fallback) {
  const char* value = std::getenv(name);
  return value != nullptr ? value : fallback;
}

/// A file or a folder a program reads: the setting called name, if it's set,
/// or else path in the repository the program was built from, so it runs from
/// any folder. Where the repository hasn't got it, as in a Docker image, which
/// leaves the repository behind, path is from the folder it runs in. A path in
/// neither comes back from the repository, where an error should send you.
std::string FileSetting(const char* name, const std::string& path);

/// The same, for a file the repository keeps at path while a release keeps it
/// at released, beside its programs, as the content is in common/content in
/// the repository and in content in the servers' download. The repository's
/// path wins when the program's repository has it, and released, from the
/// folder it runs in, when it hasn't.
std::string FileSetting(const char* name, const std::string& path,
                        const std::string& released);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_SETTINGS_H_
