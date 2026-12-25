#include "client/platform/args.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include "absl/strings/str_cat.h"
#endif

#ifdef __ANDROID__
#include "client/ports/android/intent.h"
#endif

namespace nanommo {

namespace {

bool Udp(std::string_view transport) { return transport == "udp"; }

#ifdef __EMSCRIPTEN__
std::optional<std::string> PageParameter(std::string_view name) {
  const std::string value = emscripten_run_script_string(
      absl::StrCat("new URLSearchParams(window.location.search).get('", name,
                   "') || ''")
          .c_str());
  return value.empty() ? std::nullopt : std::optional(value);
}
#endif

}  // namespace

Args ArgsFromCommandLine(std::span<const char* const> words) {
  if (words.size() > 1 && std::string_view(words[0]) == "--pack") {
    Args args = ArgsFromCommandLine(words.subspan(2));
    args.pack = words[1];
    return args;
  }
  Args args;
  if (words.empty()) {
    return args;
  }
  if (std::string_view(words[0]) == "--offline") {
    args.offline = true;
    return args;
  }
  if (std::string_view(words[0]) == "--watch" && words.size() > 1) {
    args.offline = true;
    args.watch = words[1];
    args.land = words.size() > 2 ? words[2] : "";
    return args;
  }
  if (std::string_view(words[0]) == "--view" && words.size() > 1) {
    args.offline = true;
    args.watch = words[1];
    args.view = words.size() > 2 ? words[2] : "";
    return args;
  }
  args.host = words[0];
  args.udp = words.size() < 2 || Udp(words[1]);
  return args;
}

Args ArgsFromExtras(std::optional<std::string> host,
                    std::optional<std::string> transport, bool offline) {
  return {.host = std::move(host),
          .udp = !transport || Udp(*transport),
          .offline = offline};
}

Args StartedWith([[maybe_unused]] int argc, [[maybe_unused]] char* argv[]) {
#ifdef __ANDROID__
  // raylib's android_main passes only the app name in argv.
  return ArgsFromExtras(android::StringExtra("host"),
                        android::StringExtra("transport"),
                        android::BooleanExtra("offline"));
#elif defined(__EMSCRIPTEN__)
  return ArgsFromExtras(PageParameter("gateway"), std::nullopt,
                        PageParameter("offline") == "1");
#else
  return ArgsFromCommandLine(
      std::span<const char* const>(argv + 1, argv + argc));
#endif
}

}  // namespace nanommo
