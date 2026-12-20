#include "client/ports/android/log.h"

#include <android/log.h>

#include <iostream>
#include <streambuf>
#include <string>

namespace nanommo {

namespace {

// A stream's buffer that keeps a line until it ends, and hands it to logcat.
class LogcatBuffer final : public std::streambuf {
 public:
  explicit LogcatBuffer(int priority) : priority_(priority) {}

 protected:
  int_type overflow(int_type character) override {
    if (character == '\n') {
      __android_log_write(priority_, "nanommo", line_.c_str());
      line_.clear();
    } else if (character != traits_type::eof()) {
      line_ += traits_type::to_char_type(character);
    }
    return traits_type::not_eof(character);
  }

 private:
  int priority_;
  std::string line_;
};

}  // namespace

void LogToLogcat() {
  static LogcatBuffer out(ANDROID_LOG_INFO);
  static LogcatBuffer err(ANDROID_LOG_ERROR);
  std::cout.rdbuf(&out);
  std::cerr.rdbuf(&err);
}

}  // namespace nanommo
