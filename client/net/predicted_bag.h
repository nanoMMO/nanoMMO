#ifndef NANOMMO_CLIENT_NET_PREDICTED_BAG_H_
#define NANOMMO_CLIENT_NET_PREDICTED_BAG_H_

#include <cstdint>
#include <optional>

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The bag a step ahead of the server, an item action done at once to a copy by
/// the server's rules, saving a round trip. The server's bag replaces it at a
/// new revision, or the copy goes if that's late, as when refused.
class PredictedBag {
 public:
  /// In seconds.
  static constexpr float kPatience = 1.0f;

  explicit PredictedBag(const ItemTable& items) : items_(items) {}

  /// The bag to show, with the frame's seconds gone by: ours while we're
  /// ahead, or the server's.
  protocol::Inventory Shown(const protocol::Inventory& server, float seconds);

  /// What the player asked for, done to the bag shown, if the rules allow it.
  void Act(const protocol::Inventory& server,
           const protocol::ItemAction& action);

  bool ahead() const { return ahead_.has_value(); }

 private:
  const ItemTable& items_;
  std::optional<protocol::Inventory> ahead_;
  // The server's revision when we went ahead, and how long we've waited.
  uint32_t revision_ = 0;
  float waited_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_PREDICTED_BAG_H_
