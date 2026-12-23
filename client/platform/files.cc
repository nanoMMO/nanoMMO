#include "client/platform/files.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>  // NOLINT(build/c++17)
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <raylib.h>

namespace nanommo {

namespace {

constexpr float kBetweenLooks = 0.5f;

std::map<std::string, std::filesystem::file_time_type> TimesIn(
    const std::string& folder, const std::vector<std::string>& extensions) {
  std::map<std::string, std::filesystem::file_time_type> times;
  std::error_code error;
  for (const std::filesystem::directory_entry& file :
       std::filesystem::directory_iterator(folder, error)) {
    if (std::ranges::find(extensions, file.path().extension().string()) !=
        extensions.end()) {
      times[file.path().filename().string()] = file.last_write_time(error);
    }
  }
  return times;
}

}  // namespace

std::string AppFolder() {
#ifdef __ANDROID__
  return "";
#elif defined(__APPLE__)
  std::string folder = GetApplicationDirectory();
  constexpr std::string_view kPrograms = "/Contents/MacOS/";
  if (folder.ends_with(kPrograms)) {
    folder.replace(folder.size() - kPrograms.size(), kPrograms.size(),
                   "/Contents/Resources/");
  }
  return folder;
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

ContentWatch::ContentWatch(std::string folder,
                           std::vector<std::string> extensions)
    : folder_(std::move(folder)),
      extensions_(std::move(extensions)),
      times_(TimesIn(folder_, extensions_)) {}

std::vector<std::string> ContentWatch::Saved(float seconds) {
  waited_ += seconds;
  if (waited_ < kBetweenLooks) {
    return {};
  }
  waited_ = 0.0f;
  std::map<std::string, std::filesystem::file_time_type> times =
      TimesIn(folder_, extensions_);
  std::vector<std::string> saved;
  for (const auto& [name, time] : times) {
    if (const auto before = times_.find(name);
        before == times_.end() || before->second != time) {
      saved.push_back(name);
    }
  }
  times_ = std::move(times);
  return saved;
}

}  // namespace nanommo
