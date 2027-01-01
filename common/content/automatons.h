#ifndef NANOMMO_COMMON_CONTENT_AUTOMATONS_H_
#define NANOMMO_COMMON_CONTENT_AUTOMATONS_H_

#include <cstdint>
#include <string_view>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/content/automatons.pb.h"
#include "common/content/rig.pb.h"
#include "common/content/world.pb.h"

namespace nanommo {

/// Unrolls the repeats of the moves. CheckAutomatons() needs the rig.
absl::StatusOr<automatons::Automatons> ParseAutomatons(std::string_view text);

/// Checks each figure on the players' rig, and that those the lands' towns and
/// castles place exist.
absl::Status CheckAutomatons(const automatons::Automatons& file,
                             const rig::Rig& rig, const world::World& world);

/// Null for an unknown name.
const automatons::Automaton* FindAutomaton(const automatons::Automatons& file,
                                           std::string_view name);

/// Null for an unknown name.
const automatons::Move* FindMove(const automatons::Automaton& automaton,
                                 std::string_view name);

/// The players' rig with the joints of the figure at the end.
rig::Rig RigOf(const automatons::Automaton& automaton, const rig::Rig& rig);

/// Pieces of the figure's sets and then the separate ones, with the right-hand
/// copies.
std::vector<automatons::Piece> PiecesOf(const automatons::Automatons& file,
                                        const automatons::Automaton& automaton);

/// Milliseconds.
uint32_t LengthOf(const automatons::Automaton& automaton,
                  const automatons::Act& act);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_AUTOMATONS_H_
