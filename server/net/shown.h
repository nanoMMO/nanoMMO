#ifndef NANOMMO_SERVER_NET_SHOWN_H_
#define NANOMMO_SERVER_NET_SHOWN_H_

#include <cstdint>
#include <optional>

#include "common/protocol/nanommo.pb.h"
#include "server/world/world.h"

namespace nanommo {

// What each player is shown of a world, as the protocol has it, whoever runs
// the world: a world server, or a client that plays on its own. A unit's
// ToProtocol puts it from the land's middle, which the world's pieces then
// put from the client's origin.

protocol::Motion ToProtocol(Motion motion);
protocol::Player ToProtocol(uint32_t id, const Player& player);
protocol::Monster ToProtocol(uint32_t id, const Monster& monster);
protocol::Npc ToProtocol(uint32_t id, const Npc& npc);

/// What a player's client hears about them each tick, who they are, experience
/// to the next level, cooldowns, rise and crafting timers, land and ground
/// seed, and the last numbered input applied with their place, from the
/// origin of the world it goes with, which it carries.
protocol::World YouIn(uint32_t id, const Player& player, uint32_t seed,
                      int land, std::optional<uint32_t> acked,
                      Position origin = {});

/// Their bag, and their quests, each as it goes when it's changed.
protocol::World BagOf(const Player& player);
protocol::World QuestsOf(const Player& player);

/// The event as the players near it get it, or nothing for a kind they don't
/// see, such as a quest taken.
std::optional<protocol::Event> ForPlayers(const Event& event);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SHOWN_H_
