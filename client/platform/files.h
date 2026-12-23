#ifndef NANOMMO_CLIENT_PLATFORM_FILES_H_
#define NANOMMO_CLIENT_PLATFORM_FILES_H_

#include <filesystem>  // NOLINT(build/c++17)
#include <map>
#include <string>
#include <vector>

namespace nanommo {

/// With a trailing slash. Empty on Android, the root of the APK's assets.
std::string AppFolder();

/// Tries fopen(), since raylib's FileExists() can't see into an APK.
bool Readable(const std::string& path);

/// Polls the mtimes of the files in a folder twice a second.
class ContentWatch {
 public:
  explicit ContentWatch(std::string folder,
                        std::vector<std::string> extensions = {".txtpb"});

  /// Names of the files added or modified since the last check.
  std::vector<std::string> Saved(float seconds);

 private:
  std::string folder_;
  std::vector<std::string> extensions_;
  std::map<std::string, std::filesystem::file_time_type> times_;
  float waited_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_FILES_H_
