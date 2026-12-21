#include "common/protocol/settings.h"

#include <sys/stat.h>

#include <cstdlib>
#include <string>

#include "absl/strings/str_cat.h"

namespace nanommo {

#ifndef __ANDROID__
namespace {

// Windows has stat, but not POSIX's access.
bool Exists(const std::string& path) {
  struct stat status;
  return stat(path.c_str(), &status) == 0;
}

}  // namespace
#endif

std::string FileSetting(const char* name, const std::string& path) {
  if (const char* value = std::getenv(name)) {
    return value;
  }
#ifdef __ANDROID__
  // An app's files are its APK's assets.
  return path;
#else
  // Not const, for the return to move it.
  std::string repository = absl::StrCat(NANOMMO_SOURCE_DIR, "/", path);
  if (Exists(repository) || !Exists(path)) {
    return repository;
  }
  return path;
#endif
}

std::string FileSetting(const char* name, const std::string& path,
                        const std::string& released) {
  if (const char* value = std::getenv(name)) {
    return value;
  }
#ifdef __ANDROID__
  return released;
#else
  std::string repository = absl::StrCat(NANOMMO_SOURCE_DIR, "/", path);
  if (Exists(repository) || !Exists(released)) {
    return repository;
  }
  return released;
#endif
}

}  // namespace nanommo
