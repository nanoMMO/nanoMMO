#ifndef NANOMMO_CLIENT_FIGURES_TELEGRAPHS_H_
#define NANOMMO_CLIENT_FIGURES_TELEGRAPHS_H_

#include <cstdint>
#include <map>

#include "common/content/monsters.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/lands.h"

namespace nanommo {

/// A monster's skill on its way, with the time left in seconds.
struct Telegraph {
  monsters::Skill skill;
  Place at;
  int storey = 0;
  float yaw = 0.0f;
  float left = 0.0f;

  /// From 0 as it shows to 1 as it lands.
  float Filled() const;
};

/// The monsters' skills on their way, from the worlds the server sends.
class Telegraphs {
 public:
  /// In seconds more than our count, past which it's the next skill.
  static constexpr float kLate = 0.25f;

  explicit Telegraphs(const MonsterTable& monsters) : kinds_(monsters.kinds) {}

  /// Monsters fighting for the faction spared show none.
  void Update(const protocol::World& world, float seconds, uint32_t spared = 0);

  const std::map<uint32_t, Telegraph>& shown() const { return shown_; }

 private:
  std::map<uint32_t, monsters::Kind> kinds_;
  std::map<uint32_t, Telegraph> shown_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_TELEGRAPHS_H_
