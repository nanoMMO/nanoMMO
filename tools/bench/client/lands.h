#ifndef NANOMMO_TOOLS_BENCH_CLIENT_LANDS_H_
#define NANOMMO_TOOLS_BENCH_CLIENT_LANDS_H_

#include <cstdint>

#include "common/content/content.h"

namespace nanommo {

/// Prints what each land costs the client, as tables for docs/benchmarking.md.
/// The time and memory of its Terrain and of the parts of
/// Renderer::set_terrain(), and what the GPU holds at each quality. Needs an
/// OpenGL context.
void MeasureLands(const Content& content, uint32_t seed, int runs);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BENCH_CLIENT_LANDS_H_
