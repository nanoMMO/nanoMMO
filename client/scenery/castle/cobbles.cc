#include "client/scenery/castle/cobbles.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <utility>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/castle/masonry.h"

namespace nanommo {

namespace {

// In meters.
constexpr float kShows = 95.0f;

uint32_t Packed(Color color) {
  return static_cast<uint32_t>(ColorToInt(color));
}

void AddStone(Masonry& masonry, const Face& face) {
  const Vector3 normal = FaceNormal(face.a, face.b, face.c);
  const auto corner = [&](Vector3 at) {
    return Masonry::Corner{at, normal, {at.x, at.z}, face.color};
  };
  masonry.Add(corner(face.a), corner(face.b), corner(face.c), Stuff::kStone);
}

}  // namespace

world::Paving PavingOf(const Quarry& quarry, float cobble) {
  world::Paving paving;
  paving.set_cobble(cobble);
  paving.set_stone(Packed(quarry.flags.tint));
  paving.set_joint(Packed(quarry.stones.mortar));
  return paving;
}

void AddCobbles(Masonry& masonry, const CobbleBed& bed,
                const world::Paving& paving) {
  for (const Raised& raised : LayCobbles(bed, paving, Paved(paving))) {
    for (const Face& face : raised.parts.fine) {
      AddStone(masonry, face);
    }
  }
}

void AddCobbles(CastleModel& model, const CobbleBed& bed,
                const world::Paving& paving, std::span<const Slab> slabs,
                bool inside) {
  std::map<std::pair<int, int>, Works> patches;
  const auto patch_at = [&](float x, float z) -> Works& {
    return patches[{static_cast<int>(std::floor(x / kPatch)),
                    static_cast<int>(std::floor(z / kPatch))}];
  };
  for (const Raised& raised : LayCobbles(bed, paving, Paved(paving))) {
    Masonry& stones = patch_at(raised.at.x, raised.at.z).fine;
    for (const Face& face : raised.parts.fine) {
      AddStone(stones, face);
    }
  }
  const Color mortar = GetColor(paving.joint());
  for (const Slab& slab : slabs) {
    const Vector3& first = slab.corners[0];
    const Vector3& last = slab.corners[2];
    Works& works =
        patch_at((first.x + last.x) / 2.0f, (first.z + last.z) / 2.0f);
    const auto lay = [&](Masonry& masonry, Stuff stuff, float under) {
      std::array<Masonry::Corner, 4> corners;
      for (std::size_t k = 0; k < corners.size(); ++k) {
        const Vector3& at = slab.corners[k];
        corners[k] = {{at.x, at.y - under, at.z},
                      {0.0f, 1.0f, 0.0f},
                      {at.x, at.z},
                      stuff == Stuff::kStone ? mortar : slab.tints[k]};
      }
      masonry.Add(corners[0], corners[1], corners[2], corners[3], stuff);
    };
    lay(works.main, Stuff::kStone, kBedUnder);
    lay(works.shut, Stuff::kFlags, 0.0f);
  }
  for (auto& [cell, works] : patches) {
    AddPart(model, {.works = std::move(works),
                    .near = kShows,
                    .inside = inside,
                    .flat = true});
  }
}

}  // namespace nanommo
