#ifndef NANOMMO_CLIENT_UI_LOOKS_HAND_H_
#define NANOMMO_CLIENT_UI_LOOKS_HAND_H_

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <imgui.h>

namespace nanommo::looks {

/// Screen coordinates. Shapes are clockwise.
using Path = std::vector<ImVec2>;

/// Hash of seed, in [0, 1).
float Chance(uint32_t seed);

/// Smooth 1D value noise in [-1, 1], one random value per unit.
float Drift(float at, uint32_t seed);

ImU32 Mixed(ImU32 from, ImU32 to, float share);

/// Straight line with evenly spaced points, for strokes of varying width.
Path Between(ImVec2 from, ImVec2 to, int points = 6);
Path Rect(ImVec2 min, ImVec2 max);
Path Round(ImVec2 centre, float radius, int sides = 40);
Path Moved(Path path, ImVec2 by);
Path Turned(Path path, ImVec2 about, float radians);
/// Offset along the normals, inward if negative.
Path Grown(const Path& path, float by);
Path Clockwise(Path path);

/// Parses one shape of an SVG path with absolute M, L, C, Q and Z. bends is the
/// number of segments per curve.
Path Drawn(const char* path, int bends = 8);

/// Subdivides the sides into irregular facets of about
/// step. Corners stay in place.
Path Knifed(const Path& path, uint32_t seed, float step, float depth);

void Fill(ImDrawList* draw, const Path& path, ImU32 color);

/// Half of the width at a share of the length.
using Width = std::function<float(float share)>;
Width Even(float width);
/// Narrow at both ends.
Width Swelling(float width);
Width Tapering(float width);

void Stroke(ImDrawList* draw, const Path& path, const Width& width, ImU32 color,
            bool closed = false);

/// Parallel strokes from the edge inward, gap apart and up to about reach long.
void Hatch(ImDrawList* draw, const Path& path, float radians, float gap,
           float reach, float width, uint32_t seed, ImU32 color);

float Length(const Path& path, bool closed);
Path Resampled(const Path& path, bool closed, float step);

ImVec2 Extent(ImFont* font, float size, const std::string& text);
void Write(ImDrawList* draw, ImFont* font, float size, ImVec2 at, ImU32 color,
           const std::string& text);
/// Text with an outline of reach pixels in the block color.
void WriteCut(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
              ImU32 color, ImU32 block, float reach, const std::string& text);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_HAND_H_
