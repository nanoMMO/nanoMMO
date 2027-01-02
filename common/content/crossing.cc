#include "common/content/crossing.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// Meters.
constexpr float kTaperIn = 1.1f;
constexpr float kTaperWide = 0.95f;
constexpr float kWayInHalf = 2.8f;
constexpr float kGuardedPast = 3.0f;
constexpr float kOpenPast = 9.0f;
constexpr float kSignpostTop = 3.2f;
// Of the arch in a ruin, over the ruin's wall.
constexpr float kArchTop = 5.4f;

float Radians(float degrees) { return degrees * kPi / 180.0f; }

float Dice(uint32_t seed, int i, int die) {
  return static_cast<float>(Hash(seed, i, die) & 0xffff) / 65535.0f;
}

// Clockwise from north.
float YawTo(float x, float z) { return std::atan2(x, -z); }

float Out(const world::Crossing& crossing, const world::Gate& gate) {
  return std::hypot(gate.x() - crossing.x(), gate.z() - crossing.z());
}

float ReachOf(const world::Crossing& crossing) {
  return crossing.across() / 2.0f + kCrossingSteps;
}

// Side of the platform that has to stay clear, in radians.
struct Opening {
  float yaw = 0.0f;
  float half = 0.0f;
};

}  // namespace

Place GateAxes::At(float across, float out) const {
  return {.x = x + across * std::cos(yaw) + out * std::sin(yaw),
          .z = z + across * std::sin(yaw) - out * std::cos(yaw)};
}

bool AtCrossing(const world::Crossing& crossing, const world::Gate& gate) {
  return Out(crossing, gate) < crossing.across() / 2.0f;
}

GateAxes AxesOf(const world::Crossing& crossing, const world::Gate& gate) {
  return {.x = gate.x(),
          .z = gate.z(),
          .yaw = YawTo(gate.x() - crossing.x(), gate.z() - crossing.z())};
}

std::optional<float> FacingOf(const world::Land& land,
                              const world::Gate& gate) {
  if (gate.has_facing()) {
    const float facing = Radians(gate.facing());
    return std::atan2(std::sin(facing), -std::cos(facing));
  }
  const world::Crossing& crossing = land.crossing();
  if (!AtCrossing(crossing, gate)) {
    return std::nullopt;
  }
  return std::atan2(crossing.x() - gate.x(), crossing.z() - gate.z());
}

bool HasPillars(const world::Land& land, const world::Gate& gate) {
  return !land.dungeon() && !AtCrossing(land.crossing(), gate);
}

std::vector<Taper> TapersOf(const world::Land& land) {
  const world::Crossing& crossing = land.crossing();
  const world::Tapers& tapers = crossing.tapers();
  const float out = crossing.across() / 2.0f - kTaperIn;
  if (tapers.count() == 0 || out <= 0.0f) {
    return {};
  }
  const auto half = [out](float wide) {
    return std::asin(std::min(wide / out, 1.0f));
  };
  std::vector<Opening> openings = {
      {.yaw = Radians(crossing.facing()), .half = half(kWayInHalf)}};
  for (const world::Gate& gate : land.gates()) {
    if (AtCrossing(crossing, gate)) {
      openings.push_back(
          {.yaw = AxesOf(crossing, gate).yaw, .half = half(kGateYard)});
    }
  }
  for (Opening& opening : openings) {
    opening.yaw = std::remainder(opening.yaw, 2.0f * kPi);
  }
  std::ranges::sort(openings, {}, &Opening::yaw);
  struct Gap {
    float from = 0.0f;
    float arc = 0.0f;
    int count = 0;
  };
  std::vector<Gap> gaps;
  for (std::size_t k = 0; k < openings.size(); ++k) {
    const Opening& next = openings[(k + 1) % openings.size()];
    const float from = openings[k].yaw + openings[k].half;
    const float turn = k + 1 < openings.size() ? 0.0f : 2.0f * kPi;
    gaps.push_back({.from = from,
                    .arc = std::max(next.yaw - next.half + turn - from, 0.0f)});
  }
  for (uint32_t k = 0; k < tapers.count(); ++k) {
    std::ranges::max_element(gaps, {}, [](const Gap& gap) {
      return gap.arc / static_cast<float>(gap.count + 1);
    })->count++;
  }
  std::vector<Taper> placed;
  for (const Gap& gap : gaps) {
    for (int k = 0; k < gap.count; ++k) {
      const int i = static_cast<int>(placed.size());
      const auto dice = [&](int die) { return Dice(crossing.seed(), i, die); };
      const float yaw =
          gap.from +
          gap.arc * (static_cast<float>(k) + 0.5f + 0.24f * (dice(0) - 0.5f)) /
              static_cast<float>(gap.count);
      const float reach = out - 0.45f * dice(1);
      placed.push_back({.x = crossing.x() + reach * std::sin(yaw),
                        .z = crossing.z() - reach * std::cos(yaw),
                        .height = tapers.height().smallest() +
                                  tapers.height().spread() * dice(2),
                        .wide = kTaperWide * (0.88f + 0.3f * dice(3)),
                        .seed = Hash(crossing.seed(), i, 4)});
    }
  }
  return placed;
}

std::vector<Pad> PadsOf(const world::Crossing& crossing) {
  const float half = crossing.across() / 2.0f;
  const float reach = ReachOf(crossing);
  return {{.x = crossing.x(),
           .z = crossing.z(),
           .radius = reach + 1.0f,
           .height = crossing.height() - kCrossingRise,
           .fade = crossing.slope(),
           .open = reach + kOpenPast},
          {.x = crossing.x(),
           .z = crossing.z(),
           .radius = half + 0.3f,
           .height = crossing.height(),
           .fade = kCrossingSteps}};
}

Crossing GuardedBy(const world::Crossing& crossing) {
  return {.x = crossing.x(),
          .z = crossing.z(),
          .radius = ReachOf(crossing) + kGuardedPast};
}

std::vector<Footprint> FootprintsOf(const world::Land& land) {
  const world::Crossing& crossing = land.crossing();
  std::vector<Footprint> footprints;
  for (const Taper& taper : TapersOf(land)) {
    footprints.push_back({.x = taper.x,
                          .z = taper.z,
                          .half_x = 0.5f * taper.wide,
                          .round = true,
                          .top = taper.height,
                          .carries = false});
  }
  for (const world::Signpost& post : crossing.signposts()) {
    footprints.push_back({.x = post.x(),
                          .z = post.z(),
                          .half_x = 0.12f,
                          .round = true,
                          .top = kSignpostTop,
                          .carries = false});
  }
  for (const world::Gate& gate : land.gates()) {
    if (!AtCrossing(crossing, gate)) {
      continue;
    }
    const GateAxes axes = AxesOf(crossing, gate);
    const auto round = [&](float across, float out, float radius, float top,
                           bool carries = true) {
      const Place at = axes.At(across, out);
      footprints.push_back({.x = at.x,
                            .z = at.z,
                            .half_x = radius,
                            .round = true,
                            .top = top,
                            .carries = carries});
    };
    if (gate.has_basalt()) {
      const float tall = gate.basalt().height();
      round(0.0f, kMarkOut + 0.4f, 2.4f, tall);
      round(-3.1f, kMarkOut - 0.3f, 2.0f, 0.55f * tall);
      round(3.2f, kMarkOut, 2.0f, 0.68f * tall);
      round(-4.7f, kMarkOut - 1.4f, 1.2f, 0.9f);
      round(4.9f, kMarkOut - 1.2f, 1.2f, 1.3f);
      round(2.3f, kMarkOut + 2.9f, 1.3f, tall);
    } else if (gate.has_ruin()) {
      const Place at = axes.At(0.0f, kMarkOut - 0.5f);
      footprints.push_back({.x = at.x,
                            .z = at.z,
                            .half_x = 4.2f,
                            .half_z = 0.85f,
                            .yaw = axes.yaw,
                            .top = std::max(gate.ruin().height(), kArchTop),
                            .carries = false});
    } else if (gate.has_banners()) {
      const float side = 0.78f * gate.banners().height();
      round(0.0f, kMarkOut, 1.7f, 2.9f);
      round(-1.75f, kMarkOut + 0.15f, 1.2f, 2.0f);
      round(1.8f, kMarkOut + 0.3f, 1.0f, 1.7f);
      round(-3.0f, kMarkOut - 0.5f, 0.3f, side, false);
      round(3.0f, kMarkOut - 0.5f, 0.3f, side, false);
    }
  }
  return footprints;
}

absl::Status CheckCrossing(const world::Land& land) {
  const world::Crossing& crossing = land.crossing();
  const auto gate_at = [&land](const world::Gate& gate) {
    return absl::StrCat(land.name(), "'s gate at ", gate.x(), ", ", gate.z());
  };
  if (!land.has_crossing()) {
    for (const world::Gate& gate : land.gates()) {
      if (gate.mark_case() != world::Gate::MARK_NOT_SET || gate.inlay() != 0) {
        return absl::InvalidArgumentError(
            absl::StrCat(gate_at(gate),
                         " has a mark or an inlay, which are for the gates of "
                         "a crossing"));
      }
    }
    return absl::OkStatus();
  }
  const std::string whose = absl::StrCat(land.name(), "'s crossing");
  if (crossing.name().empty()) {
    return absl::InvalidArgumentError(absl::StrCat(whose, " has no name"));
  }
  if (crossing.across() <= 0.0f || crossing.height() <= 0.0f ||
      crossing.slope() <= 0.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat(whose, " needs an across, a height and a slope above 0"));
  }
  if (crossing.tapers().count() > 0 &&
      crossing.tapers().height().smallest() <= 0.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat(whose, " has tapers without a height"));
  }
  const world::Town& town = land.town();
  const float reach = ReachOf(crossing) + crossing.slope();
  const float from_town = std::hypot(crossing.x(), crossing.z()) - reach;
  if (town.radius() > 0.0f &&
      from_town < WallToward(town, crossing.x(), crossing.z()).outside) {
    return absl::InvalidArgumentError(absl::StrCat(
        whose, " comes within ", from_town, " m of the middle, into the town"));
  }
  const float half = crossing.across() / 2.0f;
  std::vector<const world::Gate*> on_it;
  for (const world::Gate& gate : land.gates()) {
    if (!AtCrossing(crossing, gate)) {
      if (gate.mark_case() != world::Gate::MARK_NOT_SET || gate.inlay() != 0) {
        return absl::InvalidArgumentError(absl::StrCat(
            gate_at(gate), " has a mark or an inlay, and is off the crossing"));
      }
      continue;
    }
    const float out = Out(crossing, gate);
    if (out + kGatePillars + 1.0f > half || out < kArrival + kGateYard) {
      return absl::InvalidArgumentError(absl::StrCat(
          gate_at(gate), " is ", out,
          " m from the center of the crossing, "
          "which needs from ",
          kArrival + kGateYard, " to ", half - kGatePillars - 1.0f));
    }
    for (const world::Gate* other : on_it) {
      if (std::hypot(gate.x() - other->x(), gate.z() - other->z()) <
          2.0f * kGateYard) {
        return absl::InvalidArgumentError(
            absl::StrCat(gate_at(gate), " is too close to the one at ",
                         other->x(), ", ", other->z()));
      }
    }
    const float turn = AxesOf(crossing, gate).yaw - Radians(crossing.facing());
    if (std::abs(std::remainder(turn, 2.0f * kPi)) < kPi / 4.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat(gate_at(gate), " stands in the way in to the crossing"));
    }
    on_it.push_back(&gate);
  }
  if (on_it.empty()) {
    return absl::InvalidArgumentError(absl::StrCat(whose, " has no gates"));
  }
  return absl::OkStatus();
}

}  // namespace nanommo
