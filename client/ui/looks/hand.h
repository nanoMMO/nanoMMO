#ifndef NANOMMO_CLIENT_UI_LOOKS_HAND_H_
#define NANOMMO_CLIENT_UI_LOOKS_HAND_H_

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <imgui.h>

namespace nanommo::looks {

/// Points on the screen. A shape's go round it clockwise.
using Path = std::vector<ImVec2>;

/// From 0 to 1, and the same for the same seed.
float Chance(uint32_t seed);

/// Smooth, from -1 to 1, with about a turn for each step of one.
float Drift(float at, uint32_t seed);

ImU32 Mixed(ImU32 from, ImU32 to, float share);

/// A straight line, whose width can change at its points.
Path Between(ImVec2 from, ImVec2 to, int points = 6);
Path Rect(ImVec2 min, ImVec2 max);
Path Round(ImVec2 centre, float radius, int sides = 40);
Path Moved(Path path, ImVec2 by);
Path Turned(Path path, ImVec2 about, float radians);
/// Outwards, or inwards below 0.
Path Grown(const Path& path, float by);
Path Clockwise(Path path);

/// M, L, C, Q and Z, all absolute, as in an SVG path. One shape a string.
Path Drawn(const char* path, int bends = 8);

/// Short straight facets, as a knife leaves. The corners stay.
Path Knifed(const Path& path, uint32_t seed, float step, float depth);

/// Long shallow waves, as shears leave. The corners stay.
Path Sheared(const Path& path, uint32_t seed, float step, float depth);

/// Bites out of the edge, as where a flake came off.
Path Chipped(const Path& path, uint32_t seed, float step, float depth);

void Fill(ImDrawList* draw, const Path& path, ImU32 color);

/// Half the width at a share of the way along it.
using Width = std::function<float(float share)>;
Width Even(float width);
/// Thin where the tool goes in and comes out.
Width Swelling(float width);
Width Tapering(float width);

void Stroke(ImDrawList* draw, const Path& path, const Width& width, ImU32 color,
            bool closed = false);

/// Cuts that come in over the shape's edge, side by side, and end inside it.
void Hatch(ImDrawList* draw, const Path& path, float radians, float gap,
           float reach, float width, uint32_t seed, ImU32 color);

/// Stitches along the path, each a little off the line. Returns how many.
int Stitches(ImDrawList* draw, const Path& path, bool closed, float length,
             float gap, float width, uint32_t seed, ImU32 color,
             float share = 1.0f, ImU32 holes = 0);

float Length(const Path& path, bool closed);
Path Resampled(const Path& path, bool closed, float step);

ImVec2 Extent(ImFont* font, float size, const std::string& text);
void Write(ImDrawList* draw, ImFont* font, float size, ImVec2 at, ImU32 color,
           const std::string& text);
/// With the block left standing round the letters.
void WriteCut(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
              ImU32 color, ImU32 block, float reach, const std::string& text);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_HAND_H_
