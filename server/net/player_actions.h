#ifndef NANOMMO_SERVER_NET_PLAYER_ACTIONS_H_
#define NANOMMO_SERVER_NET_PLAYER_ACTIONS_H_

#include <cstdint>
#include <set>

#include "common/protocol/nanommo.pb.h"
#include "server/net/clients.h"
#include "server/net/held_players.h"
#include "server/net/party_service.h"
#include "server/storage/deliveries.h"
#include "server/telemetry/metrics.h"
#include "server/world/copies.h"
#include "server/world/storyteller.h"

namespace nanommo {

/// What players do with NPCs, items and each other, and the deliveries.
class PlayerActions {
 public:
  PlayerActions(Copies& copies, Clients& clients, HeldPlayers& held,
                const PartyService& parties, Storyteller& storyteller,
                Deliveries* deliveries, Metrics& metrics);

  /// Refuses item changes, once the next instance loads the bags.
  void Stop() { stopped_ = true; }

  /// Talking, shopping, designs and quests.
  void ActWithNpcs(uint32_t id, const protocol::Input& input);

  void Item(uint32_t id, const protocol::ItemAction& action);

  /// Trades, duels, professions, mounts and gates.
  void Act(uint32_t id, const protocol::Input& input);

  void Claim(std::set<uint32_t> ids);

 private:
  void Talk(uint32_t id, const protocol::Talk& talk);
  void Learn(uint32_t id, const protocol::Learn& learn);
  void Buy(uint32_t id, const protocol::Buy& buy);
  void TakeQuest(uint32_t id, const protocol::Quest& quest);
  void Hear(uint32_t id, const protocol::Quest& quest);
  void TurnIn(uint32_t id, const protocol::Quest& quest);
  void GiveUp(uint32_t id, uint32_t quest);
  void Trade(uint32_t id, const protocol::TradeAction& action);
  void Duel(uint32_t id, const protocol::DuelAction& action);
  void Craft(uint32_t id, const protocol::CraftAction& action);
  void Fish(uint32_t id, const protocol::FishAction& action);
  void Deliver(const Delivery& delivery);

  Copies& copies_;
  Clients& clients_;
  HeldPlayers& held_;
  const PartyService& parties_;
  Storyteller& storyteller_;
  Deliveries* deliveries_;
  Metrics& metrics_;
  /// Deliveries whose player was told that the bag is full.
  std::set<uint32_t> waiting_;
  bool stopped_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_PLAYER_ACTIONS_H_
