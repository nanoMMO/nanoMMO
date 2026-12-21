#ifndef NANOMMO_CLIENT_NET_PREDICTED_BAG_H_
#define NANOMMO_CLIENT_NET_PREDICTED_BAG_H_

#include <cstdint>
#include <optional>

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Does an item action at once on a copy, until the server's bag comes.
class PredictedBag {
 public:
  /// In seconds.
  static constexpr float kPatience = 1.0f;

  explicit PredictedBag(const ItemTable& items) : items_(items) {}

  protocol::Inventory Shown(const protocol::Inventory& server, float seconds);

  /// Done to the bag shown, if the rules allow it.
  void Act(const protocol::Inventory& server,
           const protocol::ItemAction& action);

  bool ahead() const { return ahead_.has_value(); }

 private:
  const ItemTable& items_;
  std::optional<protocol::Inventory> ahead_;
  // The server's revision when we went ahead, and the seconds since.
  uint32_t revision_ = 0;
  float waited_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_PREDICTED_BAG_H_
