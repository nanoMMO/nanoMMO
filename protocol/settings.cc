#include "protocol/settings.h"

#include <unistd.h>

#include <cstdlib>
#include <string>

#include "absl/strings/str_cat.h"

namespace nanommo {

#ifndef __ANDROID__
namespace {

bool Exists(const std::string& path) { return access(path.c_str(), F_OK) == 0; }

}  // namespace
#endif

std::string FileSetting(const char* name, const std::string& path) {
  if (const char* value = std::getenv(name)) {
    return value;
  }
#ifdef __ANDROID__
  // An app's files are its APK's assets, by their paths from the top, and the
  // repository is on the machine that built it.
  return path;
#else
  // The build puts the repository's folder in NANOMMO_SOURCE_DIR.
  // Not const, so that returning it moves it.
  std::string repository = absl::StrCat(NANOMMO_SOURCE_DIR, "/", path);
  if (Exists(repository) || !Exists(path)) {
    return repository;
  }
  return path;
#endif
}

}  // namespace nanommo
