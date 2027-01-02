#ifndef NANOMMO_CLIENT_UI_TALK_WINDOW_H_
#define NANOMMO_CLIENT_UI_TALK_WINDOW_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "client/ui/meeting.h"
#include "common/content/content.h"
#include "common/protocol/chat.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Asks a storyteller for a story, or shows what an NPC says for a quest.
class TalkWindow {
 public:
  explicit TalkWindow(const Content& content) : content_(content) {}

  void Open(uint32_t npc, std::string name);

  /// Opens on the first page for a quest that waits for this NPC. False if
  /// there's none.
  bool Hear(const Figure& npc, const protocol::Quests& yours);

  bool open() const { return npc_.has_value(); }
  /// 0 while it's closed.
  uint32_t npc() const { return npc_.value_or(0); }
  void Close() { npc_.reset(); }

  /// Reports the NPC as met once the last page shows.
  std::optional<protocol::Input> Build(const Company& company);

  /// The NPC, once the player has asked for its other window.
  std::optional<uint32_t> TakeMore() {
    return std::exchange(more_, std::nullopt);
  }

 private:
  struct Told {
    uint32_t quest = 0;
    int meet = 0;
    int page = 0;
    bool reported = false;
  };

  std::optional<protocol::Input> BuildTold(const Company& company, uint32_t npc,
                                           Told& told, bool* open);
  std::optional<protocol::Input> BuildStory(uint32_t npc, bool* open);

  const Content& content_;
  std::optional<uint32_t> npc_;
  std::string name_;
  std::optional<Told> told_;
  std::optional<uint32_t> more_;
  bool focus_ = false;
  std::array<char, kMaxChatLength + 1> words_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TALK_WINDOW_H_
