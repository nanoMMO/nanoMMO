#ifndef NANOMMO_SERVER_LOGIN_CHARACTERS_H_
#define NANOMMO_SERVER_LOGIN_CHARACTERS_H_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/protocol/nanommo.pb.h"
#include "server/storage/database.h"

namespace nanommo {

/// An account's characters, which the login server lists, makes and deletes.
/// Each is in one world, by its id, with a name nobody else in that world has.
/// What a world saves of them, it saves by that id (Players).
class Characters {
 public:
  /// The most each of a character's looks can be, as its column keeps it.
  static constexpr uint32_t kMostLook = 255;

  explicit Characters(Database& database) : database_(database) {}

  /// All the account's characters, in all the worlds, the oldest first, with
  /// what they wear, from what MySQL has: what a world has saved in Redis and
  /// not yet flushed shows a few seconds later.
  absl::StatusOr<std::vector<protocol::CharacterListing>> List(
      uint32_t account);

  /// A new character, kitted out on first entry and looking as chosen or as its
  /// id picks. Errors are InvalidArgument for name or looks, AlreadyExists for
  /// a taken name and ResourceExhausted at kCharactersPerWorld.
  absl::StatusOr<uint32_t> Create(
      uint32_t account, const std::string& world, const std::string& name,
      const std::optional<protocol::Looks>& looks = std::nullopt);

  /// Deletes the account's character, with its skills and its bag, or says
  /// NotFound when the account has no character with that id.
  absl::Status Delete(uint32_t account, uint32_t id);

  /// The world the account's character is in, or NotFound when the account
  /// has no character with that id.
  absl::StatusOr<std::string> WorldOf(uint32_t account, uint32_t id);

 private:
  Database& database_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_LOGIN_CHARACTERS_H_
