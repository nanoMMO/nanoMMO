#include "client/platform/files.h"

#include <raylib.h>

#include <cstdio>
#include <filesystem>  // NOLINT(build/c++17)
#include <map>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

constexpr float kBetweenLooks = 0.5f;

std::map<std::string, std::filesystem::file_time_type> TimesIn(
    const std::string& folder) {
  std::map<std::string, std::filesystem::file_time_type> times;
  std::error_code error;
  for (const std::filesystem::directory_entry& file :
       std::filesystem::directory_iterator(folder, error)) {
    if (file.path().extension() == ".txtpb") {
      times[file.path().filename().string()] = file.last_write_time(error);
    }
  }
  return times;
}

}  // namespace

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

ContentWatch::ContentWatch(std::string folder)
    : folder_(std::move(folder)), times_(TimesIn(folder_)) {}

std::vector<std::string> ContentWatch::Saved(float seconds) {
  waited_ += seconds;
  if (waited_ < kBetweenLooks) {
    return {};
  }
  waited_ = 0.0f;
  std::map<std::string, std::filesystem::file_time_type> times =
      TimesIn(folder_);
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
