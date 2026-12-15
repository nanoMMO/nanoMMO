#ifndef NANOMMO_CLIENT_UI_TALK_WINDOW_H_
#define NANOMMO_CLIENT_UI_TALK_WINDOW_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "client/figures/animator.h"
#include "common/protocol/chat.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A window to talk to an NPC, such as the storyteller, which opens when the
/// player clicks it.
class TalkWindow {
 public:
  void Open(uint32_t npc, std::string name);

  bool open() const { return npc_.has_value(); }
  void Close() { npc_.reset(); }

  /// Draws the window, while it's open. Returns what the player says to the
  /// NPC, once they ask, and closes, as it does when the player walks away
  /// from the NPC.
  std::optional<protocol::Talk> Build(const std::vector<Figure>& figures);

 private:
  std::optional<uint32_t> npc_;
  std::string name_;
  bool focus_ = false;
  // One more for the zero at the end.
  std::array<char, kMaxChatLength + 1> words_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TALK_WINDOW_H_
