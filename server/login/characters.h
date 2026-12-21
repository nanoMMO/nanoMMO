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

class Characters {
 public:
  /// What a look's column holds.
  static constexpr uint32_t kMostLook = 255;

  explicit Characters(Database& database) : database_(database) {}

  /// The oldest first. MySQL is a few seconds behind the worlds.
  absl::StatusOr<std::vector<protocol::CharacterListing>> List(
      uint32_t account);

  /// AlreadyExists for a taken name. Up to kCharactersPerWorld for an account.
  absl::StatusOr<uint32_t> Create(
      uint32_t account, const std::string& world, const std::string& name,
      const std::optional<protocol::Looks>& looks = std::nullopt);

  absl::Status Delete(uint32_t account, uint32_t id);

  absl::StatusOr<std::string> WorldOf(uint32_t account, uint32_t id);

 private:
  Database& database_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_LOGIN_CHARACTERS_H_
