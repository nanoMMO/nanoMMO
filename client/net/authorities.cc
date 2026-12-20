#include "client/net/authorities.h"

#if !defined(_WIN32)
#include <fcntl.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>  // NOLINT(build/c++17)
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include "absl/status/status.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/strip.h"

#include "client/platform/files.h"
#include "common/protocol/settings.h"
#include "common/protocol/tls.h"

namespace nanommo {

namespace {

// The line before the certificate starts so, and ends with the day.
constexpr std::string_view kTrustedFor = "# trusted for ";
constexpr std::string_view kOn = " on ";

// The longest name DNS has room for.
constexpr std::size_t kLongestName = 253;

// Writes text to a new file at path, which the player alone can read, and
// onto the disk before it's closed. A link someone left there isn't followed.
absl::Status WriteNew(const std::filesystem::path& path,
                      const std::string& text) {
#if defined(_WIN32)
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out << text;
  out.close();
  if (!out) {
    return absl::InternalError(absl::StrCat("couldn't write ", path.string()));
  }
  return absl::OkStatus();
#else
  const int file = open(
      path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
  if (file < 0) {
    return absl::InternalError(absl::StrCat("couldn't write ", path.string(),
                                            ": ", std::strerror(errno)));
  }
  std::string_view left = text;
  while (!left.empty()) {
    const ssize_t wrote = write(file, left.data(), left.size());
    if (wrote < 0 && errno == EINTR) {
      continue;
    }
    if (wrote <= 0) {
      break;
    }
    left.remove_prefix(static_cast<std::size_t>(wrote));
  }
  const bool kept = left.empty() && fsync(file) == 0;
  if (close(file) != 0 || !kept) {
    return absl::InternalError(absl::StrCat("couldn't write ", path.string(),
                                            ": ", std::strerror(errno)));
  }
  return absl::OkStatus();
#endif
}

// Puts the folder's list of files onto the disk, with a rename in it.
void SyncFolder([[maybe_unused]] const std::filesystem::path& folder) {
#if !defined(_WIN32)
  if (const int list = open(folder.c_str(), O_RDONLY | O_CLOEXEC); list >= 0) {
    fsync(list);
    close(list);
  }
#endif
}

}  // namespace

absl::StatusOr<std::string> AuthorityFile(const std::string& folder,
                                          const std::string& host,
                                          uint16_t port) {
  const bool named = std::ranges::all_of(host, [](char c) {
    return absl::ascii_isalnum(static_cast<unsigned char>(c)) || c == '.' ||
           c == '-';
  });
  if (host.empty() || host.size() > kLongestName || !named ||
      host.front() == '.' || port == 0) {
    return absl::InvalidArgumentError(
        absl::StrCat("an authority's file can't be named after ", host));
  }
  return (std::filesystem::path(folder) /
          absl::StrCat("server-", absl::AsciiStrToLower(host), "_", port,
                       ".pem"))
      .string();
}

absl::Status SaveAuthority(const std::string& file, const std::string& address,
                           const std::string& pem, const std::string& day) {
  const std::filesystem::path path(file);
  const std::filesystem::path folder = path.parent_path();
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  // Someone who could write in the folder could choose whom the client
  // trusts.
  if (!error) {
    std::filesystem::permissions(folder, std::filesystem::perms::owner_all,
                                 error);
  }
  if (error) {
    return absl::InternalError(
        absl::StrCat("couldn't make ", folder.string(), ": ", error.message()));
  }
  // Written beside it and then put in its place, so a client that stops
  // halfway, or a computer that loses its power, leaves the one it had.
  std::filesystem::path written = path;
  written += ".new";
  std::filesystem::remove(written, error);
  absl::Status saved = WriteNew(
      written, absl::StrCat(kTrustedFor, address, kOn, day, "\n", pem));
  if (saved.ok()) {
    std::filesystem::rename(written, path, error);
    if (error) {
      saved = absl::InternalError(
          absl::StrCat("couldn't save ", file, ": ", error.message()));
    }
  }
  if (!saved.ok()) {
    std::filesystem::remove(written, error);
    return saved;
  }
  SyncFolder(folder);
  return absl::OkStatus();
}

std::optional<SavedAuthority> ReadAuthority(const std::string& file) {
  std::ifstream in(std::filesystem::path(file), std::ios::binary);
  if (!in) {
    return std::nullopt;
  }
  const std::string text{std::istreambuf_iterator<char>(in),
                         std::istreambuf_iterator<char>()};
  SavedAuthority saved;
  const std::string_view line =
      std::string_view(text).substr(0, std::min(text.find('\n'), text.size()));
  if (const std::size_t on = line.rfind(kOn);
      line.starts_with(kTrustedFor) && on != std::string_view::npos) {
    saved.day =
        absl::StripTrailingAsciiWhitespace(line.substr(on + kOn.size()));
  }
  saved.fingerprint = Fingerprint(text).value_or("");
  return saved;
}

std::optional<std::string> AuthorityFor(const std::string& saved,
                                        bool packaged) {
  std::error_code error;
  if (std::filesystem::exists(std::filesystem::path(saved), error)) {
    return saved;
  }
  const char* variable = std::getenv("NANOMMO_TLS_CA");
  if (packaged) {
    return variable == nullptr ? std::nullopt
                               : std::optional<std::string>(variable);
  }
  std::string ours = FileSetting("NANOMMO_TLS_CA", "tls/ca.crt");
  if (variable != nullptr || Readable(ours)) {
    return ours;
  }
  return std::nullopt;
}

}  // namespace nanommo
