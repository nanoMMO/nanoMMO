#ifndef NANOMMO_SERVER_WORLD_BATTLEFIELD_H_
#define NANOMMO_SERVER_WORLD_BATTLEFIELD_H_

#include <chrono>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "common/content/campus.h"
#include "server/world/scene.h"
#include "server/world/units.h"

namespace nanommo {

class Field;

/// Damage of a tower to a player, before armor.
struct TowerHit {
  uint32_t player = 0;
  /// Monster kind of the tower.
  uint32_t kind = 0;
  int damage = 0;
};

/// Campus Martius in a World, with the standards, the towers and what happens
/// as they fall. Field has the units.
class Battlefield {
 public:
  explicit Battlefield(Scene& scene);
  ~Battlefield();

  Battlefield(const Battlefield&) = delete;
  Battlefield& operator=(const Battlefield&) = delete;

  /// Opens Campus Martius with a neutral warden at each standard.
  void Reset();

  /// nullptr until Reset().
  const Field* field() const { return field_.get(); }
  Field* field() { return field_.get(); }

  /// Hands over the standards and towers that fell to the attacks.
  void Settle(std::chrono::nanoseconds time);

  /// Towers throw at a random player in reach out of those who hit them. Returns
  /// the balls that land in this step.
  std::vector<TowerHit> Defend(std::chrono::nanoseconds time);

  /// Restores towers that nobody has hit for a while.
  void Mend(std::chrono::nanoseconds time);

  void Count(BattleKill kill) { kills_.push_back(kill); }

  std::vector<BattleKill> TakeKills() { return std::exchange(kills_, {}); }
  std::vector<Capture> TakeCaptures() { return std::exchange(captures_, {}); }
  std::vector<Razing> TakeRazings() { return std::exchange(razings_, {}); }

 private:
  void SettleStandards(std::chrono::nanoseconds time);
  void Raze();
  /// Faction 0 spawns a neutral warden.
  void Raise(const campus::Point& point, uint32_t faction);

  Scene& scene_;
  std::unique_ptr<Field> field_;
  std::vector<BattleKill> kills_;
  std::vector<Capture> captures_;
  std::vector<Razing> razings_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_BATTLEFIELD_H_
