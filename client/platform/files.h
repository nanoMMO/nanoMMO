#ifndef NANOMMO_CLIENT_PLATFORM_FILES_H_
#define NANOMMO_CLIENT_PLATFORM_FILES_H_

#include <filesystem>  // NOLINT(build/c++17)
#include <map>
#include <string>
#include <vector>

namespace nanommo {

/// Ends in a slash, or is empty on Android for the top of the APK's assets.
std::string AppFolder();

/// Opens it to find out, as raylib's FileExists sees no file inside an APK.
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
