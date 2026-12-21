#ifndef NANOMMO_SERVER_NET_SHOWN_H_
#define NANOMMO_SERVER_NET_SHOWN_H_

#include <cstdint>
#include <optional>

#include "common/protocol/nanommo.pb.h"
#include "server/world/world.h"

namespace nanommo {

// What players are shown, for a world server and a client that plays alone.

protocol::Motion ToProtocol(Motion motion);
protocol::Player ToProtocol(uint32_t id, const Player& player);
protocol::Monster ToProtocol(uint32_t id, const Monster& monster);
protocol::Npc ToProtocol(uint32_t id, const Npc& npc);

protocol::World YouIn(uint32_t id, const Player& player, uint32_t seed,
                      int land, std::optional<uint32_t> acked,
                      Position origin = {});

protocol::World BagOf(const Player& player);
protocol::World QuestsOf(const Player& player);

/// None for a kind they don't see, such as a quest taken.
std::optional<protocol::Event> ForPlayers(const Event& event);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SHOWN_H_
