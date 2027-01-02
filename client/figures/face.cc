#include "client/figures/face.h"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include <raymath.h>

namespace nanommo {

namespace {

// A line bends round the head at the ends of the pieces.
constexpr int kLinePieces = 3;

void AddLine(std::vector<FacePiece>& pieces, const figures::EyeLine& line,
             float height, uint32_t color) {
  const Vector2 from{line.from().x(), line.from().y() + height};
  const Vector2 to{line.to().x(), line.to().y() + height};
  const Vector2 along = Vector2Normalize(Vector2Subtract(to, from));
  const Vector2 up{-along.y, along.x};
  const auto edge = [&](int piece, float side) {
    const float share = static_cast<float>(piece) / kLinePieces;
    const float half = 0.5f * Lerp(line.from_width(), line.to_width(), share);
    return Vector2Add(Vector2Lerp(from, to, share),
                      Vector2Scale(up, side * half));
  };
  for (int i = 0; i < kLinePieces; ++i) {
    pieces.push_back({.outline = {edge(i, 1.0f), edge(i + 1, 1.0f),
                                  edge(i + 1, -1.0f), edge(i, -1.0f)},
                      .color = color,
                      .line = true});
  }
}

// The part of a convex outline with x * side >= 0.
std::vector<Vector2> Half(const std::vector<Vector2>& outline, float side) {
  std::vector<Vector2> half;
  for (std::size_t i = 0; i < outline.size(); ++i) {
    const Vector2 a = outline[i];
    const Vector2 b = outline[(i + 1) % outline.size()];
    if (a.x * side >= 0.0f) {
      half.push_back(a);
    }
    if (a.x * b.x < 0.0f) {
      half.push_back(Vector2Lerp(a, b, a.x / (a.x - b.x)));
    }
  }
  return half;
}

}  // namespace

std::vector<FacePiece> EyePieces(const figures::Figures& figures,
                                 const FacePick& pick) {
  std::vector<FacePiece> pieces;
  if (pick.eyes < 0 || pick.eyes >= figures.eyes_size()) {
    return pieces;
  }
  FacePiece eye{.color = figures.face().eye_color()};
  float top = 0.0f;
  float bottom = 0.0f;
  for (const figures::Point& corner : figures.eyes(pick.eyes).outline()) {
    eye.outline.push_back({corner.x(), corner.y()});
    top = std::max(top, corner.y());
    bottom = std::min(bottom, corner.y());
  }
  pieces.push_back(std::move(eye));
  if (pick.lines >= 0 && pick.lines < figures.eye_lines_size()) {
    const figures::EyeLines& lines = figures.eye_lines(pick.lines);
    const uint32_t color = figures.face().line_color();
    if (lines.has_brow()) {
      AddLine(pieces, lines.brow(), top, color);
    }
    if (lines.has_under()) {
      AddLine(pieces, lines.under(), bottom, color);
    }
  }
  return pieces;
}

std::vector<FacePiece> MouthPieces(const figures::Figures& figures,
                                   const FacePick& pick) {
  if (pick.mouth < 0 || pick.mouth >= figures.mouths_size()) {
    return {};
  }
  std::vector<Vector2> outline;
  for (const figures::Point& corner : figures.mouths(pick.mouth).outline()) {
    outline.push_back({corner.x(), corner.y()});
  }
  if (outline.empty()) {
    return {};
  }
  const uint32_t color = figures.face().mouth_color();
  const uint32_t half = figures.face().half_color();
  return {{.outline = Half(outline, 1.0f),
           .color = half == 0 ? color
                              : static_cast<uint32_t>(ColorToInt(ColorTint(
                                    GetColor(color), GetColor(half))))},
          {.outline = Half(outline, -1.0f), .color = color}};
}

}  // namespace nanommo
