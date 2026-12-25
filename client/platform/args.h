#ifndef NANOMMO_CLIENT_PLATFORM_ARGS_H_
#define NANOMMO_CLIENT_PLATFORM_ARGS_H_

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace nanommo {

struct Args {
  std::optional<std::string> host;
  bool udp = true;
  bool offline = false;
  std::optional<std::string> watch;
  std::string land;
  /// --view, the name of the creature, skill, item or land to look at, or empty
  /// for the first creature.
  std::optional<std::string> view;
  /// --pack, an encrypted content pack to read instead of the content folder.
  std::optional<std::string> pack;

  bool operator==(const Args&) const = default;
};

inline constexpr std::string_view kThisComputer = "localhost";

/// The host's loopback address as seen from the Android emulator.
inline constexpr std::string_view kEmulatorsComputer = "10.0.2.2";

/// `nanommo_client [--pack FILE] [HOST [udp|tcp]]`,
/// or `--offline`, or `--watch FOLDER [LAND]`, or `--view FOLDER [NAME]` in
/// place of the host.
Args ArgsFromCommandLine(std::span<const char* const> words);

/// `am start --es host 192.168.1.20 --es transport tcp`, or
/// `am start --ez offline true`.
Args ArgsFromExtras(std::optional<std::string> host,
                    std::optional<std::string> transport, bool offline);

/// Reads the command line, the intent extras on Android, or ?gateway= and
/// ?offline=1 of the page URL in a browser.
Args StartedWith(int argc, char* argv[]);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_ARGS_H_
