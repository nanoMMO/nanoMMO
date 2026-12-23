#ifndef NANOMMO_COMMON_CONTENT_GRAPH_H_
#define NANOMMO_COMMON_CONTENT_GRAPH_H_

#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "smollergraph/graph.h"

#include "common/content/content.h"

namespace nanommo {

/// Name of the Player node, the source of the reachability queries.
inline constexpr char kNewPlayer[] = "A new player";

/// Adds the content as labeled nodes. Relationships are steps of progression,
/// such as DROPS, TEACHES and MAKES.
absl::Status AddContentGraph(const Content& content,
                             smollergraph::Graph& graph);

/// A line per unreachable node, and per quest with an unreachable monster or
/// NPC to meet.
absl::StatusOr<std::vector<std::string>> Unreachable(
    const smollergraph::Graph& graph);

/// Items that a chain of recipes turns back into themselves.
absl::StatusOr<std::vector<std::string>> Cycles(
    const smollergraph::Graph& graph);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_GRAPH_H_
