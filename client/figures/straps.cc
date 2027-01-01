#include "client/figures/straps.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/shade.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
// Faces that turn by less share a smooth normal.
constexpr float kCrease = 40.0f * DEG2RAD;

SkinSpot Moved(SkinSpot spot, Vector3 by) {
  spot.at = Vector3Add(spot.at, by);
  return spot;
}

}  // namespace

int SkinSheet::Add(const SkinSpot& spot) {
  spots_.push_back(spot);
  around_.emplace_back();
  return static_cast<int>(spots_.size()) - 1;
}

void SkinSheet::Add(int a, int b, int c, Vector3 out, Color color) {
  const Vector3 cross =
      Vector3CrossProduct(Vector3Subtract(spots_[b].at, spots_[a].at),
                          Vector3Subtract(spots_[c].at, spots_[a].at));
  const float area = Vector3Length(cross);
  if (area < 1e-10f) {
    return;
  }
  const bool turned = Vector3DotProduct(cross, out) < 0.0f;
  if (turned) {
    std::swap(b, c);
  }
  for (const int corner : {a, b, c}) {
    around_[corner].push_back(static_cast<int>(faces_.size()));
  }
  faces_.push_back(
      {.corners = {a, b, c},
       .normal = Vector3Scale(cross, (turned ? -1.0f : 1.0f) / area),
       .area = area,
       .color = color});
}

void SkinSheet::Add(int a, int b, int c, int d, Vector3 out, Color color) {
  Add(a, b, c, out, color);
  Add(a, c, d, out, color);
}

void SkinSheet::Take(figures::Surface surface,
                     std::vector<SkinCorner>& corners) const {
  const float alike = std::cos(kCrease);
  for (const Face& face : faces_) {
    for (const int corner : face.corners) {
      Vector3 normal{};
      for (const int other : around_[corner]) {
        const Face& beside = faces_[other];
        if (Vector3DotProduct(face.normal, beside.normal) >= alike) {
          normal = Vector3Add(normal, Vector3Scale(beside.normal, beside.area));
        }
      }
      const SkinSpot& spot = spots_[corner];
      corners.push_back({.at = spot.at,
                         .normal = Vector3Normalize(normal),
                         .color = face.color,
                         .bones = spot.bones,
                         .weights = spot.weights,
                         .surface = surface});
    }
  }
}

void LayStrap(std::span<const StrapPlace> places, float width, float height,
              Color color, figures::Surface surface,
              std::vector<SkinCorner>& corners, bool loop) {
  if (places.size() < 2) {
    return;
  }
  SkinSheet sheet;
  std::vector<std::array<int, 4>> rows;
  for (const StrapPlace& place : places) {
    const Vector3 aside = Vector3Scale(place.side, 0.5f * width);
    const Vector3 up = Vector3Scale(place.normal, height);
    const Vector3 sunk = Vector3Scale(place.normal, -0.5f * height);
    rows.push_back(
        {sheet.Add(Moved(place.spot, Vector3Add(aside, sunk))),
         sheet.Add(Moved(place.spot, Vector3Add(aside, up))),
         sheet.Add(Moved(place.spot, Vector3Subtract(up, aside))),
         sheet.Add(Moved(place.spot, Vector3Subtract(sunk, aside)))});
  }
  const Color flank = Shade(color, 0.7f);
  for (std::size_t i = 0; i + (loop ? 0 : 1) < rows.size(); ++i) {
    const auto& a = rows[i];
    const auto& b = rows[(i + 1) % rows.size()];
    const StrapPlace& place = places[i];
    sheet.Add(a[1], a[2], b[2], b[1], place.normal, color);
    sheet.Add(a[0], a[1], b[1], b[0], place.side, flank);
    sheet.Add(a[2], a[3], b[3], b[2], Vector3Negate(place.side), flank);
  }
  if (!loop) {
    const auto& first = rows.front();
    const auto& last = rows.back();
    sheet.Add(first[0], first[1], first[2], first[3],
              Vector3Negate(places.front().along), flank);
    sheet.Add(last[0], last[1], last[2], last[3], places.back().along, flank);
  }
  sheet.Take(surface, corners);
}

void AddStud(const StrapPlace& place, float radius, float height, Color color,
             std::vector<SkinCorner>& corners) {
  constexpr int kCorners = 6;
  SkinSheet sheet;
  const int tip = sheet.Add(
      Moved(place.spot, Vector3Scale(place.normal, height + 0.7f * radius)));
  std::vector<int> ring;
  for (int i = 0; i < kCorners; ++i) {
    const float turn = 2.0f * kPi * static_cast<float>(i) / kCorners;
    ring.push_back(sheet.Add(Moved(
        place.spot,
        Vector3Add(
            Vector3Scale(place.normal, 0.8f * height),
            Vector3Add(Vector3Scale(place.along, radius * std::cos(turn)),
                       Vector3Scale(place.side, radius * std::sin(turn)))))));
  }
  for (int i = 0; i < kCorners; ++i) {
    sheet.Add(tip, ring[i], ring[(i + 1) % kCorners], place.normal, color);
  }
  sheet.Take(figures::STEEL, corners);
}

void AddBuckle(const StrapPlace& place, float width, float height, float metre,
               Color color, std::vector<SkinCorner>& corners) {
  const float bar = std::max(0.24f * width, 0.0035f * metre);
  const float across = 0.5f * width + bar;
  const float along = 0.42f * width + bar;
  const float top = height + std::max(0.2f * width, 0.004f * metre);
  SkinSheet sheet;
  const auto corner = [&](float x, float y, float up) {
    return sheet.Add(
        Moved(place.spot, Vector3Add(Vector3Scale(place.normal, up),
                                     Vector3Add(Vector3Scale(place.along, x),
                                                Vector3Scale(place.side, y)))));
  };
  constexpr std::array<std::array<float, 2>, 4> kTurns = {
      {{1.0f, 1.0f}, {-1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}}};
  std::array<std::array<int, 4>, 4> posts{};
  for (std::size_t i = 0; i < posts.size(); ++i) {
    const auto [x, y] = kTurns[i];
    posts[i] = {corner(x * along, y * across, 0.0f),
                corner(x * along, y * across, top),
                corner(x * (along - bar), y * (across - bar), top),
                corner(x * (along - bar), y * (across - bar), 0.0f)};
  }
  const Color flank = Shade(color, 0.7f);
  for (std::size_t i = 0; i < posts.size(); ++i) {
    const auto& a = posts[i];
    const auto& b = posts[(i + 1) % posts.size()];
    const Vector3 out = Vector3Add(
        Vector3Scale(place.along, kTurns[i][0] + kTurns[(i + 1) % 4][0]),
        Vector3Scale(place.side, kTurns[i][1] + kTurns[(i + 1) % 4][1]));
    sheet.Add(a[1], b[1], b[2], a[2], place.normal, color);
    sheet.Add(a[0], b[0], b[1], a[1], out, flank);
    sheet.Add(a[2], b[2], b[3], a[3], Vector3Negate(out), flank);
  }
  const float slim = 0.4f * bar;
  sheet.Add(corner(-along, slim, top), corner(along, slim, top),
            corner(along, -slim, top), corner(-along, -slim, top), place.normal,
            color);
  sheet.Take(figures::STEEL, corners);
}

}  // namespace nanommo
