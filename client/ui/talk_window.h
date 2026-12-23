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

/// Text conversation with an NPC, such as the storyteller.
class TalkWindow {
 public:
  void Open(uint32_t npc, std::string name);

  bool open() const { return npc_.has_value(); }
  void Close() { npc_.reset(); }

  std::optional<protocol::Talk> Build(const std::vector<Figure>& figures);

 private:
  std::optional<uint32_t> npc_;
  std::string name_;
  bool focus_ = false;
  std::array<char, kMaxChatLength + 1> words_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TALK_WINDOW_H_
