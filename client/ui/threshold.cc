#include "client/ui/threshold.h"

#include <cstdint>
#include <optional>

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/key_prompt.h"

namespace nanommo {

std::optional<uint32_t> Threshold::Update(float seconds, int land, Place at,
                                          bool dead) {
  if (dead || land != land_) {
    *this = {};
    land_ = land;
  }
  if (dead) {
    return std::nullopt;
  }
  const Gate* gate = GateInReach(land, at.x, at.z);
  offer_ = gate != nullptr ? std::optional<int>(gate->to) : std::nullopt;
  if (!taken_) {
    if (wanted_ && wanted_ == offer_) {
      Ask(*gate);
    }
    return std::nullopt;
  }
  const bool waited = *taken_ >= kTaking;
  *taken_ += seconds;
  if (*taken_ >= kTaking + kPatience) {
    taken_.reset();
  }
  return !waited && (!taken_ || *taken_ >= kTaking)
             ? std::optional<uint32_t>(static_cast<uint32_t>(to_))
             : std::nullopt;
}

std::optional<int> Threshold::Offered(bool loot) const {
  return loot || taken_ ? std::nullopt : offer_;
}

void Threshold::Ask(const Gate& gate) {
  if (taken_) {
    return;
  }
  if (offer_ != gate.to) {
    wanted_ = gate.to;
    return;
  }
  wanted_.reset();
  to_ = gate.to;
  taken_ = 0.0f;
}

bool DrawPrompt(const Land& to, Vector2 under, bool touch) {
  return DrawKeyPrompt("Gate", Tr("Travel to"), LandTitle(to), under, touch);
}

}  // namespace nanommo
