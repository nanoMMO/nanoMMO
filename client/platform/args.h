#ifndef NANOMMO_CLIENT_PLATFORM_ARGS_H_
#define NANOMMO_CLIENT_PLATFORM_ARGS_H_

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace nanommo {

/// What the client is started with.
struct Args {
  std::optional<std::string> host;
  bool udp = true;
  bool offline = false;
  std::optional<std::string> watch;
  std::string land;
  /// From --pack, a sealed content pack to read in place of the content folder.
  std::optional<std::string> pack;

  bool operator==(const Args&) const = default;
};

inline constexpr std::string_view kThisComputer = "localhost";

/// The Android emulator's name for the computer it runs on.
inline constexpr std::string_view kEmulatorsComputer = "10.0.2.2";

/// As in `nanommo_client play.example.com tcp`, or `nanommo_client --offline`.
Args ArgsFromCommandLine(std::span<const char* const> words);

/// As in `am start ... --es host 192.168.1.20`, or `--ez offline true`.
Args ArgsFromExtras(std::optional<std::string> host,
                    std::optional<std::string> transport, bool offline);

/// From the command line, or from the intent on Android.
Args StartedWith(int argc, char* argv[]);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_ARGS_H_
