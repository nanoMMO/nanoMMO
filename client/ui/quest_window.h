#ifndef NANOMMO_CLIENT_UI_QUEST_WINDOW_H_
#define NANOMMO_CLIENT_UI_QUEST_WINDOW_H_

#include <raylib.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A window with the quests an NPC gives, which opens when the player clicks
/// them.
class QuestWindow {
 public:
  explicit QuestWindow(const Content& content) : content_(content) {}

  void Open(uint32_t npc, uint32_t kind, std::string name,
            std::vector<uint32_t> quests);

  bool open() const { return npc_.has_value(); }
  void Close() { npc_.reset(); }

  /// Draws the window while open, with each quest's offer, ask and reward, a
  /// button to take it, the player's progress, or a button to turn it in once
  /// done. Returns the take or turn-in as an input.
  std::optional<protocol::Input> Build(const std::vector<Figure>& figures,
                                       const protocol::Quests& yours);

 private:
  const Content& content_;
  std::optional<uint32_t> npc_;
  uint32_t kind_ = 0;
  std::string name_;
  std::vector<uint32_t> quests_;
};

/// The player's quests, on T: those they're on, and those they've done, each
/// with who gave it, what it asks for, how far they've got, and what it gives,
/// and a way to give one up, wherever they are.
class QuestLog {
 public:
  explicit QuestLog(const Content& content) : content_(content) {}

  bool visible() const { return visible_; }
  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }
  void Open() { visible_ = true; }

  /// Draws the window, while it's open. Returns the input that gives up the
  /// quest picked, once the player says they're sure.
  std::optional<protocol::Input> Build(const protocol::Quests& yours);

 private:
  const Content& content_;
  bool visible_ = false;
  // The quest shown, by its id, and whether we're asking if they're sure
  // they want to give it up.
  uint32_t picked_ = 0;
  bool giving_up_ = false;
};

/// Marks each NPC who has a quest for the player: '?' for one they've done,
/// to turn in, over '!' for one they can take.
void MarkQuestGivers(std::vector<Figure>& figures, const Content& content,
                     const protocol::Quests& yours);

/// The player's quests from the top, with their kill counts, right-aligned to
/// at under the minimap on a computer, or one quest from at rightwards on
/// touch. True when clicked.
bool DrawQuestTracker(const Content& content, const protocol::Quests& yours,
                      Vector2 at, bool touch);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_QUEST_WINDOW_H_
