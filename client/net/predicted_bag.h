#ifndef NANOMMO_CLIENT_NET_PREDICTED_BAG_H_
#define NANOMMO_CLIENT_NET_PREDICTED_BAG_H_

#include <cstdint>
#include <optional>

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Client-side prediction of bag actions, until the server's next revision.
class PredictedBag {
 public:
  /// Seconds before an unconfirmed prediction is dropped.
  static constexpr float kPatience = 1.0f;

  explicit PredictedBag(const ItemTable& items) : items_(items) {}

  protocol::Inventory Shown(const protocol::Inventory& server, float seconds);

  /// Ignores actions the inventory rules reject.
  void Act(const protocol::Inventory& server,
           const protocol::ItemAction& action);

  bool ahead() const { return ahead_.has_value(); }

 private:
  const ItemTable& items_;
  std::optional<protocol::Inventory> ahead_;
  // Server revision before the prediction, and seconds since the last action.
  uint32_t revision_ = 0;
  float waited_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_PREDICTED_BAG_H_
