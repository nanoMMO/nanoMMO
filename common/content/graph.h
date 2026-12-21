#ifndef NANOMMO_COMMON_CONTENT_GRAPH_H_
#define NANOMMO_COMMON_CONTENT_GRAPH_H_

#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "smollergraph/graph.h"

#include "common/content/content.h"

namespace nanommo {

/// The Player node, where all paths start.
inline constexpr char kNewPlayer[] = "A new player";

/// Adds the content as labelled nodes, linked by how a player moves on.
absl::Status AddContentGraph(const Content& content,
                             smollergraph::Graph& graph);

/// A line for each thing a new player can't reach or finish.
absl::StatusOr<std::vector<std::string>> Unreachable(
    const smollergraph::Graph& graph);

/// Items that recipes turn back into themselves, which would make them free.
absl::StatusOr<std::vector<std::string>> Cycles(
    const smollergraph::Graph& graph);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_GRAPH_H_
