#ifndef NANOMMO_CLIENT_UI_PARTY_WINDOW_H_
#define NANOMMO_CLIENT_UI_PARTY_WINDOW_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"
#include "client/ui/game_menu.h"
#include "client/ui/looks/fight.h"
#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

class PartyWindow {
 public:
  static constexpr std::size_t kShown = 10;

  /// Seconds to hide the invitation after an answer, like in a duel.
  static constexpr double kAnswering = 1.0;

  /// rows draws the list, hoods the compact portraits of a phone.
  std::optional<protocol::PartyAction> Build(const protocol::Party& party,
                                             uint32_t you, Vector2 corner,
                                             bool rows, bool hoods = true);

  std::optional<protocol::PartyAction> BuildPage(const MenuPage& page,
                                                 const protocol::Party& party);

  void Follow(const protocol::Party& party, const std::vector<Figure>& figures,
              const ItemTable& items);

 private:
  std::optional<protocol::PartyAction> BuildQuestion(const std::string& from);
  void DrawHoods(const std::vector<const protocol::PartyMember*>& others,
                 Vector2 corner) const;
  looks::MemberFace FaceOf(const protocol::PartyMember& member,
                           bool leader) const;

  std::map<uint32_t, ImU32> cloths_;
  bool hovered_ = false;
  std::array<char, 17> asked_{};
  std::string asked_by_;
  double answered_ = -kAnswering;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PARTY_WINDOW_H_
