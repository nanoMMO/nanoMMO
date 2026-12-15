#include "client/platform/files.h"

#include <raylib.h>

#include <cstdio>
#include <string>

namespace nanommo {

std::string AppFolder() {
#ifdef __ANDROID__
  return "";
#else
  return GetApplicationDirectory();
#endif
}

bool Readable(const std::string& path) {
  std::FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) {
    return false;
  }
  std::fclose(file);
  return true;
}

}  // namespace nanommo
