#include "common/content/roads.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// Fraction of the banks under a deck of no given length.
constexpr float kOverBanks = 0.7f;

float Distance(Place a, Place b) {
  const float dx = b.x - a.x;
  const float dz = b.z - a.z;
  return std::sqrt(dx * dx + dz * dz);
}

Place Between(Place a, Place b, float share) {
  return {.x = a.x + (b.x - a.x) * share, .z = a.z + (b.z - a.z) * share};
}

// Share of the way from a to b at which the line crosses that from c to d.
std::optional<float> Meeting(Place a, Place b, Place c, Place d) {
  const float area = (b.x - a.x) * (d.z - c.z) - (b.z - a.z) * (d.x - c.x);
  if (area == 0.0f) {
    return std::nullopt;
  }
  const float share =
      ((c.x - a.x) * (d.z - c.z) - (c.z - a.z) * (d.x - c.x)) / area;
  const float other =
      ((c.x - a.x) * (b.z - a.z) - (c.z - a.z) * (b.x - a.x)) / area;
  return share >= 0.0f && share < 1.0f && other >= 0.0f && other < 1.0f
             ? std::optional<float>(share)
             : std::nullopt;
}

// `curve` and the distance to each of its points from the first.
struct Line {
  std::vector<Place> curve;
  std::vector<float> gone;

  explicit Line(std::vector<Place> points) : curve(std::move(points)) {
    for (std::size_t k = 0; k < curve.size(); ++k) {
      gone.push_back(k == 0 ? 0.0f
                            : gone.back() + Distance(curve[k - 1], curve[k]));
    }
  }

  Place At(float along) const {
    std::size_t k = 1;
    while (k + 1 < curve.size() && gone[k] < along) {
      ++k;
    }
    const float length = gone[k] - gone[k - 1];
    const float share = length > 0.0f ? (along - gone[k - 1]) / length : 0.0f;
    return Between(curve[k - 1], curve[k], std::clamp(share, 0.0f, 1.0f));
  }
};

RoadBridge Laid(const world::Bridge& bridge, const Line& line, float crossed,
                float length) {
  const float first = crossed - length / 2.0f;
  const float last = crossed + length / 2.0f;
  const Place from = line.At(first);
  const Place to = line.At(last);
  RoadBridge laid{.deck = {.from_x = from.x,
                           .from_z = from.z,
                           .to_x = to.x,
                           .to_z = to.z,
                           .width = bridge.width(),
                           .rise = bridge.rise(),
                           .style = bridge.style() == world::Bridge::RAMPS
                                        ? Bridge::Style::kRamps
                                        : Bridge::Style::kArch},
                  .whole = first >= Bridge::kApproach &&
                           last <= line.gone.back() - Bridge::kApproach};
  if (laid.deck.length() > 0.0f) {
    for (std::size_t k = 0; k < line.curve.size(); ++k) {
      if (line.gone[k] > first && line.gone[k] < last) {
        const auto [along, across] =
            laid.deck.Along(line.curve[k].x, line.curve[k].z);
        laid.bend = std::max(laid.bend, std::abs(across));
      }
    }
  }
  return laid;
}

}  // namespace

std::vector<Place> CurveOf(const world::Road& road) {
  std::vector<Place> curve;
  const int last = road.through_size() - 1;
  const auto place = [&](int i) {
    const world::Place& through = road.through(std::clamp(i, 0, last));
    return Place{.x = through.x(), .z = through.z()};
  };
  for (int i = 0; i < last; ++i) {
    const Place a = place(i - 1);
    const Place b = place(i);
    const Place c = place(i + 1);
    const Place d = place(i + 2);
    const int steps = std::max(1, static_cast<int>(std::ceil(Distance(b, c))));
    for (int k = i == 0 ? 0 : 1; k <= steps; ++k) {
      const float t = static_cast<float>(k) / static_cast<float>(steps);
      const auto at = [t](float p, float q, float r, float s) {
        return 0.5f * (2.0f * q + (r - p) * t +
                       (2.0f * p - 5.0f * q + 4.0f * r - s) * t * t +
                       (3.0f * q - p - 3.0f * r + s) * t * t * t);
      };
      curve.push_back(
          {.x = at(a.x, b.x, c.x, d.x), .z = at(a.z, b.z, c.z, d.z)});
    }
  }
  return curve;
}

std::vector<RoadBridge> BridgesOf(const world::Land& land) {
  std::vector<RoadBridge> bridges;
  for (int road = 0; road < land.roads_size(); ++road) {
    const world::Bridge& bridge = land.roads(road).bridge();
    if (!land.roads(road).has_bridge() || land.roads(road).through_size() < 2) {
      continue;
    }
    const Line line(CurveOf(land.roads(road)));
    for (std::size_t k = 1; k < line.curve.size(); ++k) {
      for (const world::Channel& channel : land.channels()) {
        const float length =
            bridge.length() > 0.0f
                ? bridge.length()
                : 2.0f * (std::max(channel.narrowest(), channel.widest()) +
                          kOverBanks * channel.banks());
        for (int leg = 1; leg < channel.route_size(); ++leg) {
          const world::Place& c = channel.route(leg - 1);
          const world::Place& d = channel.route(leg);
          const std::optional<float> share =
              Meeting(line.curve[k - 1], line.curve[k],
                      {.x = c.x(), .z = c.z()}, {.x = d.x(), .z = d.z()});
          if (share) {
            bridges.push_back(Laid(
                bridge, line,
                line.gone[k - 1] + *share * (line.gone[k] - line.gone[k - 1]),
                length));
            bridges.back().road = road;
          }
        }
      }
    }
  }
  return bridges;
}

}  // namespace nanommo
