#ifndef NANOMMO_CLIENT_PLATFORM_ARGS_H_
#define NANOMMO_CLIENT_PLATFORM_ARGS_H_

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace nanommo {

/// What the client is started with, which is the login server's host, if it's
/// given one, whether it talks to the worlds over UDP or over TCP, and whether
/// it plays offline, in a world of its own.
struct Args {
  std::optional<std::string> host;
  bool udp = true;
  bool offline = false;
  std::optional<std::string> watch;
  std::string land;
  /// A sealed content pack to read in place of the content folder, from
  /// --pack and a file before the other words.
  std::optional<std::string> pack;

  bool operator==(const Args&) const = default;
};

/// The name a computer reaches its own ports by, where the servers are until
/// the player types another address.
inline constexpr std::string_view kThisComputer = "localhost";

/// The Android emulator's name for the computer it runs on. Its own localhost
/// is the emulator.
inline constexpr std::string_view kEmulatorsComputer = "10.0.2.2";

/// From the command line's words after the program's name, as in
/// `nanommo_client play.example.com tcp`, or `nanommo_client --offline`.
Args ArgsFromCommandLine(std::span<const char* const> words);

/// From the extras of the intent that starts the app on Android, which has no
/// command line, as in `am start ... --es host 192.168.1.20 --es transport
/// tcp`, or `--ez offline true`.
Args ArgsFromExtras(std::optional<std::string> host,
                    std::optional<std::string> transport, bool offline);

/// What this client was started with, from main's argc and argv on a
/// computer, and from the intent on Android.
Args StartedWith(int argc, char* argv[]);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_ARGS_H_
