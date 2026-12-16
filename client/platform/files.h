#ifndef NANOMMO_CLIENT_PLATFORM_FILES_H_
#define NANOMMO_CLIENT_PLATFORM_FILES_H_

#include <filesystem>  // NOLINT(build/c++17)
#include <map>
#include <string>
#include <vector>

namespace nanommo {

/// The client files' folder, ending in a slash, which a file name follows. It's
/// the program's folder on a computer or in a page, and empty on Android, where
/// raylib's fopen reads APK assets by paths from their top.
std::string AppFolder();

/// Whether the file can be read, found out by opening it. Android's access(),
/// which raylib's FileExists asks, sees no file inside an APK.
bool Readable(const std::string& path);

class ContentWatch {
 public:
  explicit ContentWatch(std::string folder,
                        std::vector<std::string> extensions = {".txtpb"});

  std::vector<std::string> Saved(float seconds);

 private:
  std::string folder_;
  std::vector<std::string> extensions_;
  std::map<std::string, std::filesystem::file_time_type> times_;
  float waited_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_FILES_H_
