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

/// The quests an NPC gives.
class QuestWindow {
 public:
  explicit QuestWindow(const Content& content) : content_(content) {}

  void Open(uint32_t npc, uint32_t kind, std::string name,
            std::vector<uint32_t> quests);

  bool open() const { return npc_.has_value(); }
  void Close() { npc_.reset(); }

  std::optional<protocol::Input> Build(const std::vector<Figure>& figures,
                                       const protocol::Quests& yours);

 private:
  const Content& content_;
  std::optional<uint32_t> npc_;
  uint32_t kind_ = 0;
  std::string name_;
  std::vector<uint32_t> quests_;
};

/// The player's quests, on T.
class QuestLog {
 public:
  explicit QuestLog(const Content& content) : content_(content) {}

  bool visible() const { return visible_; }
  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }
  void Open() { visible_ = true; }

  std::optional<protocol::Input> Build(const protocol::Quests& yours);

  /// As a tab of the game menu.
  std::optional<protocol::Input> BuildPage(const MenuPage& page,
                                           const protocol::Quests& yours);

 private:
  void BuildList(const MenuPage& page, float wide,
                 const protocol::Quests& yours);
  std::optional<protocol::Input> BuildPicked(const MenuPage& page,
                                             const protocol::Quests& yours);

  const Content& content_;
  bool visible_ = false;
  uint32_t picked_ = 0;
  bool giving_up_ = false;
};

/// '?' for a quest to turn in, over '!' for one to take.
void MarkQuestGivers(std::vector<Figure>& figures, const Content& content,
                     const protocol::Quests& yours);

/// On touch, one quest from at rightward. True when clicked.
bool DrawQuestTracker(const Content& content, const protocol::Quests& yours,
                      Vector2 at, bool touch);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_QUEST_WINDOW_H_
