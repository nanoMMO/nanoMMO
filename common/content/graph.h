#ifndef NANOMMO_COMMON_CONTENT_GRAPH_H_
#define NANOMMO_COMMON_CONTENT_GRAPH_H_

#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "smollergraph/graph.h"

#include "common/content/content.h"

namespace nanommo {

/// The node each path starts from: someone who's just made a character, with
/// the land, the kit and the skills a new player gets.
inline constexpr char kNewPlayer[] = "A new player";

/// Adds the content to smollerGraph, a labelled node per land, kind, quest,
/// item, skill, faction and recipe, linked by the ways a new player moves on.
/// Fails on two things with one name, a name too long or a query error.
absl::Status AddContentGraph(const Content& content,
                             smollergraph::Graph& graph);

/// What's wrong with the content as a graph, a line each: what no path from a
/// new player reaches, such as "Leather Cap, an item", and each quest whose
/// monster is out of reach, which nobody can finish. Or the query's error.
absl::StatusOr<std::vector<std::string>> Unreachable(
    const smollergraph::Graph& graph);

/// Items that come back round through recipes, a line each with the way, such
/// as "Bone goes back into itself: (Bone)-[:INTO]->...", as a loop that yields
/// more than it takes makes items free. Or the query's error.
absl::StatusOr<std::vector<std::string>> Cycles(
    const smollergraph::Graph& graph);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_GRAPH_H_
