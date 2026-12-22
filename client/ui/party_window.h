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

/// The others in your party, and the question when someone asks you to join.
class PartyWindow {
 public:
  /// The rest are a scroll away.
  static constexpr std::size_t kShown = 10;

  /// In seconds, as a duel's answer does.
  static constexpr double kAnswering = 1.0;

  /// Without rows, the question alone, over the hoods a phone has of them,
  /// which a menu hides. Returns the answer, once.
  std::optional<protocol::PartyAction> Build(const protocol::Party& party,
                                             uint32_t you, Vector2 corner,
                                             bool rows, bool hoods = true);

  /// As a part of a tab of the game menu.
  std::optional<protocol::PartyAction> BuildPage(const MenuPage& page,
                                                 const protocol::Party& party);

  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }

  /// Takes the colors of the cloaks, which the woodcut puts by the names.
  void Follow(const protocol::Party& party, const std::vector<Figure>& figures,
              const ItemTable& items);

 private:
  std::optional<protocol::PartyAction> BuildQuestion(const std::string& from);
  void DrawHoods(const std::vector<const protocol::PartyMember*>& others,
                 Vector2 corner) const;
  looks::MemberFace FaceOf(const protocol::PartyMember& member,
                           bool leader) const;

  bool visible_ = true;
  int members_ = 0;
  std::map<uint32_t, ImU32> cloths_;
  bool hovered_ = false;
  std::array<char, 17> asked_{};
  std::string asked_by_;
  double answered_ = -kAnswering;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PARTY_WINDOW_H_
