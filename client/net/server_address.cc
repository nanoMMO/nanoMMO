#include "client/net/server_address.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "absl/status/status.h"
#include "absl/strings/ascii.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"

#include "client/i18n/translations.h"

namespace nanommo {

namespace {

// The longest name DNS has room for.
constexpr std::size_t kLongestName = 253;

// why is marked with N_ where it's written.
absl::Status Refused(const char* why) {
  return absl::InvalidArgumentError(Tr(why));
}

}  // namespace

std::string ServerAddress::Text() const {
  return port == kLoginPort ? host : absl::StrCat(host, ":", port);
}

absl::StatusOr<ServerAddress> ParseServerAddress(std::string_view text) {
  if (text.empty()) {
    return Refused(N_("Type the server's address, such as 192.168.1.20."));
  }
  if (std::ranges::any_of(text, absl::ascii_isspace)) {
    return Refused(N_("A server's address has no spaces in it."));
  }
  // The servers listen on IPv4 alone (server/net/listen.cc).
  if (text.front() == '[' || std::ranges::count(text, ':') > 1) {
    return Refused(
        N_("The servers listen on IPv4, so type an IPv4 address or a name."));
  }
  ServerAddress address;
  const std::size_t colon = text.find(':');
  const std::string_view host = text.substr(0, colon);
  if (colon != std::string_view::npos) {
    uint32_t port = 0;
    if (!absl::SimpleAtoi(text.substr(colon + 1), &port) || port < 1 ||
        port > UINT16_MAX) {
      return Refused(N_("A port is a number from 1 to 65535."));
    }
    address.port = static_cast<uint16_t>(port);
  }
  if (host.size() > kLongestName) {
    return Refused(N_("That's longer than a server's name can be."));
  }
  // Letters, digits and dashes, which keeps out a path or a drive's letter.
  for (const std::string_view label : absl::StrSplit(host, '.')) {
    if (label.empty() || !std::ranges::all_of(label, [](char c) {
          return absl::ascii_isalnum(static_cast<unsigned char>(c)) || c == '-';
        })) {
      return Refused(
          N_("A server's address is letters, digits, dots and dashes, with "
             "a colon before its port."));
    }
  }
  address.host = absl::AsciiStrToLower(host);
  return address;
}

}  // namespace nanommo
