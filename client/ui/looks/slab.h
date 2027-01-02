#ifndef NANOMMO_CLIENT_UI_LOOKS_SLAB_H_
#define NANOMMO_CLIENT_UI_LOOKS_SLAB_H_

#include <cstdint>

#include <imgui.h>

namespace nanommo::looks {

/// Charred wood with a rough edge, drawn by slab.frag. The grain depends on
/// seed. lit is the strength of the light on the corner of the title, [0, 1].
void Slab(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed, float alpha,
          float lit);

/// Light in a Hollow() that is empty.
inline constexpr float kEmptyLight = 0.12f;

/// A place cut into a slab, with a pool of light in the middle for what lies
/// in it. lights is the share of that light.
void Hollow(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed,
            float lights);

enum class Outline { kSquare, kRound };

/// Ember light that rises from the foot of a skill that is ready.
void FootLight(ImDrawList* draw, ImVec2 min, ImVec2 max, Outline outline);

/// The red block of a main button, for text in kChalk.
void DrawMainBlock(ImDrawList* draw, ImVec2 min, ImVec2 max, uint32_t seed,
                   bool hovered);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_SLAB_H_
