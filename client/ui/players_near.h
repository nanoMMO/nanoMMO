#ifndef NANOMMO_CLIENT_UI_PLAYERS_NEAR_H_
#define NANOMMO_CLIENT_UI_PLAYERS_NEAR_H_

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "client/figures/animator.h"
#include "client/ui/game_menu.h"

namespace nanommo {

struct PlayerNear {
  std::string name;
  /// Empty for a player without one.
  std::string guild;
  int level = 1;
  /// Meters from the player.
  float away = 0.0f;
};

/// The other players in view, nearest first. `battle` leaves out those of
/// another faction, who are enemies on a battlefield.
std::vector<PlayerNear> PlayersNear(const std::vector<Figure>& figures,
                                    bool battle);

std::vector<PlayerNear> LeaveOut(std::vector<PlayerNear> players,
                                 const std::vector<std::string_view>& names);

/// Takes the right half off a page for the players nearby. nullopt on a phone,
/// which has no room for two columns.
std::optional<MenuPage> SplitForPlayersNear(MenuPage& page);

/// The players nearby on the Party, Guild and Friends tabs. A click on a row
/// asks that player, which spares typing their name. The nearest come first as
/// the page opens, and rows keep their places from then on while players walk.
class PlayersNearList {
 public:
  /// Seconds in which a row says that the player was asked and takes no clicks.
  static constexpr double kAsked = 8.0;

  /// `ask` and `asked` are the words on a row before and after the click.
  /// Returns the name of the player to ask.
  std::optional<std::string> Build(const MenuPage& page,
                                   const std::vector<PlayerNear>& players,
                                   const char* ask, const char* asked);

  /// In the order of their rows. Called once per frame that the page is open.
  std::vector<PlayerNear> InRows(const std::vector<PlayerNear>& players);

 private:
  bool Asked(const std::string& name) const;

  // By name, in seconds of ImGui's clock.
  std::map<std::string, double> asked_at_;
  std::vector<std::string> rows_;
  // The last one with the page open.
  int frame_ = -1;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PLAYERS_NEAR_H_
