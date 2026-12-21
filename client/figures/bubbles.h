#ifndef NANOMMO_CLIENT_FIGURES_BUBBLES_H_
#define NANOMMO_CLIENT_FIGURES_BUBBLES_H_

#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A line said nearby, over the head of the player who said it.
struct SpeechBubble {
  std::string name;
  std::string text;
  float age = 0.0f;
  float life = 0.0f;
};

std::vector<std::string> BubbleRows(std::string_view text);

class Bubbles {
 public:
  /// text names an item a line links.
  void Hear(const std::deque<protocol::Chat>& lines,
            const std::function<std::string(const protocol::Chat&)>& text);
  void Update(float seconds);

  const std::vector<SpeechBubble>& bubbles() const { return bubbles_; }

 private:
  std::optional<protocol::Chat> seen_;
  std::vector<SpeechBubble> bubbles_;
};

void DrawBubbles(const Bubbles& bubbles, const std::vector<Figure>& figures,
                 const Camera3D& camera);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_BUBBLES_H_
