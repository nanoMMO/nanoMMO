#ifndef NANOMMO_CLIENT_UI_QUEST_WINDOW_H_
#define NANOMMO_CLIENT_UI_QUEST_WINDOW_H_

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/ui/game_menu.h"
#include "client/ui/meeting.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/place.h"

namespace nanommo {

class QuestWindow {
 public:
  explicit QuestWindow(const Content& content) : content_(content) {}

  void Open(uint32_t npc, uint32_t kind, std::string name,
            std::vector<uint32_t> quests, bool trades);

  bool open() const { return npc_.has_value(); }
  /// 0 while it's closed.
  uint32_t npc() const { return npc_.value_or(0); }
  void Close() { npc_.reset(); }

  /// Closes once the player has answered, unless another quest waits or the NPC
  /// has something new to say.
  std::optional<protocol::Input> Build(const Company& company,
                                       const protocol::Quests& yours);

  /// The NPC, once the player has asked for the other window.
  std::optional<uint32_t> TakeMore() {
    return std::exchange(more_, std::nullopt);
  }

 private:
  const Content& content_;
  std::optional<uint32_t> npc_;
  std::optional<uint32_t> more_;
  bool trades_ = false;
  /// What the NPC said as the player took a quest or turned one in.
  std::optional<std::vector<std::string>> answered_to_;
  uint32_t kind_ = 0;
  std::string name_;
  std::vector<uint32_t> quests_;
};

class QuestLog {
 public:
  explicit QuestLog(const Content& content) : content_(content) {}

  /// `land` indexes Lands().
  std::optional<protocol::Input> BuildPage(const MenuPage& page,
                                           const protocol::Quests& yours,
                                           int land);

  /// Cinematic that the player has asked to see again, or 0.
  uint32_t TakeReplay() { return std::exchange(replay_, 0); }

 private:
  void BuildList(const MenuPage& page, float wide,
                 const protocol::Quests& yours);
  std::optional<protocol::Input> BuildPicked(const MenuPage& page,
                                             const protocol::Quests& yours,
                                             int land);

  const Content& content_;
  uint32_t picked_ = 0;
  uint32_t replay_ = 0;
  bool giving_up_ = false;
};

/// The quests of an NPC as the window lists them, those to turn in first, then
/// new ones, those under way and finished ones. Leaves out what the player
/// can't take yet.
std::vector<uint32_t> QuestsInOrder(const Content& content,
                                    const std::vector<uint32_t>& quests,
                                    const protocol::Quests& yours);

/// What the NPC says above the quests, in the order of QuestsInOrder(). Empty
/// with a quest to turn in, since the thanks for it come first.
std::vector<std::string> SaidFirst(const Content& content, uint32_t kind,
                                   const std::vector<uint32_t>& quests,
                                   const protocol::Quests& yours);

/// Text of what a quest asks for, such as "Kill 3 Skeletons".
std::string GoalText(const Content& content, const quests::Quest& quest);

/// "2 of 3 met", for a quest with people or places, with `saved` as in
/// ReachedOf().
std::string ProgressText(const quests::Quest& quest, uint32_t saved);

/// "Go back to the Guard".
std::string GoBackText(const Content& content, const quests::Quest& quest);

/// The cinematic of a quest that the player has watched and can watch again in
/// this land, or 0. `land` indexes Lands().
uint32_t WatchedOf(const Content& content, uint32_t quest,
                   const protocol::Quests& yours, int land);

struct TrackerLine {
  enum class Kind { kTitle, kLeft, kPerson, kPlace, kDone };
  Kind kind = Kind::kTitle;
  std::string text;

  friend bool operator==(const TrackerLine&, const TrackerLine&) = default;
};

/// Lines of the tracker, quests that players start with first. A quest with
/// people to meet lists those left in the current stage, or their land from
/// another one, and one with places to visit those left, with their land from
/// another one. One with monsters to kill names their land where they don't
/// live in this one. A finished one names the giver, and their land from
/// another one. `land` indexes Lands().
std::vector<TrackerLine> TrackerLines(const Content& content,
                                      const protocol::Quests& yours, int land,
                                      bool single);

/// Places left to visit in a land, in world coordinates.
std::vector<Place> PlacesToVisit(const Content& content,
                                 const protocol::Quests& yours, int land);

/// Sets the marker of NPCs, '?' to turn in, else kToMeet if one of the quests
/// waits for the NPC, else '!' if a quest is available.
void MarkQuestGivers(std::vector<Figure>& figures, const Content& content,
                     const protocol::Quests& yours);

/// single shows the first quest alone. Returns true on a click.
bool DrawQuestTracker(const Content& content, const protocol::Quests& yours,
                      int land, Vector2 at, bool touch, bool single);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_QUEST_WINDOW_H_
