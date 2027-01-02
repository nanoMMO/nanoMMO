#include "client/platform/voice.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#if defined(__EMSCRIPTEN__)
// Defined in ports/web/library_nanommo.js.
extern "C" {
void nanommo_voice_speak(const char* text, const char* language, float speed,
                         int aloud, int urgent);
int nanommo_voice_speaking();
void nanommo_voice_hush();
}
#elif defined(__APPLE__)
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#elif defined(_WIN32)
// The build leaves out these parts of windows.h, which have names of raylib.
#undef NOGDI
#undef NOUSER
#include <windows.h>
// After windows.h.
#include <objbase.h>
#include <sapi.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace nanommo {

namespace {

#if defined(__EMSCRIPTEN__)

class PageVoice final : public Voice {
 public:
  void Speak(const std::string& text, const Manner& manner) override {
    nanommo_voice_speak(text.c_str(), manner.language.c_str(), manner.speed,
                        manner.aloud ? 1 : 0, manner.urgent ? 1 : 0);
  }
  bool Speaking() override { return nanommo_voice_speaking() != 0; }
  void Hush() override { nanommo_voice_hush(); }
};

#elif defined(__APPLE__)

id Send(id to, const char* name) {
  return reinterpret_cast<id (*)(id, SEL)>(objc_msgSend)(
      to, sel_registerName(name));
}

template <typename T>
id Send(id to, const char* name, T with) {
  return reinterpret_cast<id (*)(id, SEL, T)>(objc_msgSend)(
      to, sel_registerName(name), with);
}

id ClassOf(const char* name) {
  return reinterpret_cast<id>(objc_getClass(name));
}

id StringOf(const std::string& text) {
  return Send(ClassOf("NSString"), "stringWithUTF8String:", text.c_str());
}

class MacVoice final : public Voice {
 public:
  MacVoice() {
    dlopen("/System/Library/Frameworks/AVFoundation.framework/AVFoundation",
           RTLD_LAZY);
    reader_ = Send(Send(ClassOf("AVSpeechSynthesizer"), "alloc"), "init");
  }
  ~MacVoice() override {
    Hush();
    Send(reader_, "release");
  }

  void Speak(const std::string& text, const Manner& manner) override {
    const id words = StringOf(text);
    if (words == nullptr) {
      return;
    }
    const id line =
        Send(ClassOf("AVSpeechUtterance"), "speechUtteranceWithString:", words);
    // The scale of AVFoundation is 0.5 at the usual speed. 0.6 reads 1.6 times
    // as fast, 0.7 2.1 times and 0.8 2.8 times, as measured on macOS 26. It
    // reads no slower than 0.9 times.
    constexpr float kUsual = 0.5f;
    constexpr float kPerSpeed = 0.167f;
    Send(line, "setRate:", kUsual + kPerSpeed * (manner.speed - 1.0f));
    // Without one for the language, the system picks a voice by the text.
    if (const id voice = Send(ClassOf("AVSpeechSynthesisVoice"),
                              "voiceWithLanguage:", StringOf(manner.language));
        voice != nullptr) {
      Send(line, "setVoice:", voice);
    }
    Send(reader_, "speakUtterance:", line);
  }

  bool Speaking() override {
    return reinterpret_cast<BOOL (*)(id, SEL)>(objc_msgSend)(
               reader_, sel_registerName("isSpeaking")) != 0;
  }

  void Hush() override {
    constexpr int64_t kAtOnce = 0;
    Send(reader_, "stopSpeakingAtBoundary:", kAtOnce);
  }

 private:
  id reader_;
};

#elif defined(_WIN32)

std::wstring Wide(const std::string& text) {
  const int size = MultiByteToWideChar(
      CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring wide(static_cast<std::size_t>(size), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                      wide.data(), size);
  return wide;
}

class WindowsVoice final : public Voice {
 public:
  WindowsVoice() {
    joined_ = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    if (FAILED(CoCreateInstance(__uuidof(SpVoice), nullptr, CLSCTX_ALL,
                                IID_PPV_ARGS(&reader_)))) {
      reader_ = nullptr;
    }
  }
  ~WindowsVoice() override {
    if (reader_ != nullptr) {
      reader_->Release();
    }
    if (joined_) {
      CoUninitialize();
    }
  }

  void Speak(const std::string& text, const Manner& manner) override {
    if (reader_ == nullptr) {
      return;
    }
    // From -10, a third of the usual speed, to 10, three times.
    const float rate = 10.0f * std::log(manner.speed) / std::log(3.0f);
    reader_->SetRate(std::clamp(std::lround(rate), -10L, 10L));
    reader_->Speak(Wide(text).c_str(), SPF_ASYNC | SPF_IS_NOT_XML, nullptr);
  }

  bool Speaking() override {
    SPVOICESTATUS status{};
    return reader_ != nullptr &&
           SUCCEEDED(reader_->GetStatus(&status, nullptr)) &&
           status.dwRunningState != SPRS_DONE;
  }

  void Hush() override {
    if (reader_ != nullptr) {
      reader_->Speak(nullptr, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
    }
  }

 private:
  ISpVoice* reader_ = nullptr;
  bool joined_ = false;
};

#elif defined(__linux__) && !defined(__ANDROID__)

// A process for each line, which lasts until the line has been read.
class LinuxVoice final : public Voice {
 public:
  ~LinuxVoice() override { Hush(); }

  void Speak(const std::string& text, const Manner& manner) override {
    Hush();
    // From -100 to 100.
    const float rate = 100.0f * std::log(manner.speed) / std::log(3.0f);
    std::array<std::string, 8> words = {
        "spd-say",
        "--wait",
        "--rate",
        std::to_string(std::clamp(std::lround(rate), -100L, 100L)),
        "--language",
        manner.language,
        "--",
        text};
    std::array<char*, words.size() + 1> arguments{};
    for (std::size_t i = 0; i < words.size(); ++i) {
      arguments[i] = words[i].data();
    }
    if (posix_spawnp(&reading_, "spd-say", nullptr, nullptr, arguments.data(),
                     environ) != 0) {
      reading_ = 0;
    }
  }

  bool Speaking() override {
    if (reading_ != 0 && waitpid(reading_, nullptr, WNOHANG) != 0) {
      reading_ = 0;
    }
    return reading_ != 0;
  }

  void Hush() override {
    if (!Speaking()) {
      return;
    }
    // speech-dispatcher stops the line as the client goes away.
    kill(reading_, SIGTERM);
    waitpid(reading_, nullptr, 0);
    reading_ = 0;
  }

 private:
  pid_t reading_ = 0;
};

#else

class NoVoice final : public Voice {
 public:
  void Speak(const std::string& /*text*/, const Manner& /*manner*/) override {}
  bool Speaking() override { return false; }
  void Hush() override {}
};

#endif

}  // namespace

bool HasVoice() {
#ifdef __ANDROID__
  return false;
#else
  return true;
#endif
}

std::unique_ptr<Voice> SystemVoice() {
#if defined(__EMSCRIPTEN__)
  return std::make_unique<PageVoice>();
#elif defined(__APPLE__)
  return std::make_unique<MacVoice>();
#elif defined(_WIN32)
  return std::make_unique<WindowsVoice>();
#elif defined(__linux__) && !defined(__ANDROID__)
  return std::make_unique<LinuxVoice>();
#else
  return std::make_unique<NoVoice>();
#endif
}

}  // namespace nanommo
