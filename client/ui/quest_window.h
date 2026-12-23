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
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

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

  std::optional<protocol::Input> Build(const std::vector<Figure>& figures,
                                       const protocol::Quests& yours);

  /// The NPC, once the player has asked for its other window.
  std::optional<uint32_t> TakeMore() {
    return std::exchange(more_, std::nullopt);
  }

 private:
  const Content& content_;
  std::optional<uint32_t> npc_;
  std::optional<uint32_t> more_;
  bool trades_ = false;
  uint32_t kind_ = 0;
  std::string name_;
  std::vector<uint32_t> quests_;
};

class QuestLog {
 public:
  explicit QuestLog(const Content& content) : content_(content) {}

  std::optional<protocol::Input> BuildPage(const MenuPage& page,
                                           const protocol::Quests& yours);

 private:
  void BuildList(const MenuPage& page, float wide,
                 const protocol::Quests& yours);
  std::optional<protocol::Input> BuildPicked(const MenuPage& page,
                                             const protocol::Quests& yours);

  const Content& content_;
  uint32_t picked_ = 0;
  bool giving_up_ = false;
};

/// Text of what a quest asks for, such as "Kill 3 Skeletons".
std::string GoalText(const Content& content, const quests::Quest& quest);

struct TrackerLine {
  enum class Kind { kTitle, kLeft, kPerson, kDone };
  Kind kind = Kind::kTitle;
  std::string text;

  friend bool operator==(const TrackerLine&, const TrackerLine&) = default;
};

/// Lines of the tracker, quests that players start with first. A quest with
/// people to meet lists those left in its current stage, or its land from
/// another one. `land` indexes Lands().
std::vector<TrackerLine> TrackerLines(const Content& content,
                                      const protocol::Quests& yours, int land,
                                      bool single);

/// Sets the marker of NPCs, '?' to turn in, else kToMeet if one of the quests
/// waits for the NPC, else '!' if a quest is available.
void MarkQuestGivers(std::vector<Figure>& figures, const Content& content,
                     const protocol::Quests& yours);

/// Shows a single quest on touch. Returns true on a click.
bool DrawQuestTracker(const Content& content, const protocol::Quests& yours,
                      int land, Vector2 at, bool touch);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_QUEST_WINDOW_H_
