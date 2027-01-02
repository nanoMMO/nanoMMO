#include "client/scenery/firs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include <raymath.h>

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// The alphas world.frag reads as a bulb, a star and needles.
constexpr unsigned char kBulb = 250;
constexpr unsigned char kStarlit = 249;
constexpr unsigned char kNeedles = 252;
constexpr unsigned char kBark = 253;

// Face::grain of needles with two corners on the hem of a tier.
constexpr std::array<Vector2, 3> kHem = {
    Vector2{1.0f, 0.0f}, Vector2{1.0f, 0.0f}, Vector2{0.0f, 0.0f}};

// In meters, past which a taller fir's trunk is thicker too.
constexpr float kFirstFir = 6.5f;

void AddStar(std::vector<Face>& faces, Vector3 middle, Vector3 across,
             Vector3 out, float radius, Color color) {
  std::array<Vector3, 10> outline{};
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const float angle = kPi / 2.0f + kPi * static_cast<float>(k) / 5.0f;
    const float reach = k % 2 == 0 ? radius : radius * 0.42f;
    outline[k] = Vector3Add(
        middle, Vector3Add(Vector3Scale(across, std::cos(angle) * reach),
                           Vector3{0.0f, std::sin(angle) * reach, 0.0f}));
  }
  for (const float side : {1.0f, -1.0f}) {
    const Vector3 peak =
        Vector3Add(middle, Vector3Scale(out, side * radius * 0.28f));
    for (std::size_t k = 0; k < outline.size(); ++k) {
      AddFacing(faces, outline[k], outline[(k + 1) % outline.size()], peak,
                middle, color);
    }
  }
}

void AddLights(std::vector<Face>& faces, const world::Lights& lights,
               const Dressing& dressing) {
  const int bulbs = static_cast<int>(lights.bulbs());
  int bulb = 0;
  for (const Dressing::Bough& bough : dressing.boughs) {
    const Vector3 out = Vector3Normalize(
        Vector3Subtract(bough.tip, Vector3Lerp(bough.inside, bough.top, 0.3f)));
    for (int b = 0; b < bulbs; ++b) {
      const float along = bulbs > 1 ? 0.9f - 0.4f * static_cast<float>(b) /
                                                 static_cast<float>(bulbs - 1)
                                    : 0.9f;
      const Vector3 at = Vector3Add(Vector3Lerp(bough.top, bough.tip, along),
                                    Vector3Scale(out, 0.16f));
      AddBulb(faces, at, 0.075f,
              ColorOf(lights.colors(bulb % lights.colors_size())), bulb);
      ++bulb;
    }
  }
}

void AddBaubles(std::vector<Face>& faces, const world::Baubles& baubles,
                const Dressing& dressing) {
  int bauble = 0;
  for (const Dressing::Bough& bough : dressing.boughs) {
    if ((bough.round + bough.tier) % 2 != 0) {
      continue;
    }
    const Vector3 hung = Vector3Add(Vector3Lerp(bough.tip, bough.inside, 0.12f),
                                    {0.0f, -0.08f - baubles.size(), 0.0f});
    AddKnob(faces, hung, baubles.size(),
            ColorOf(baubles.colors(bauble % baubles.colors_size())));
    ++bauble;
  }
}

void AddPresents(std::vector<Face>& faces, const world::Presents& presents,
                 const Dressing& dressing, const Frame& frame, uint32_t seed) {
  const Color ribbon = ColorOf(presents.ribbon());
  const float yaw = std::atan2(frame.right.z, frame.right.x);
  const int count = static_cast<int>(presents.count());
  for (int p = 0; p < count; ++p) {
    const float angle = 2.0f * kPi *
                        (static_cast<float>(p) + 0.4f * Roll(seed, p, 3)) /
                        static_cast<float>(count);
    const float out = dressing.presents + dressing.spread * Roll(seed, p, 4);
    const Frame box =
        FrameAt(frame.At(out * std::cos(angle), -dressing.ground - 0.1f,
                         out * std::sin(angle)),
                yaw + 2.0f * kPi * Roll(seed, p, 5));
    const float w = 0.3f + 0.16f * Roll(seed, p, 6);
    const float d = 0.28f + 0.16f * Roll(seed, p, 7);
    const float h = 0.3f + 0.18f * Roll(seed, p, 8);
    AddBox(faces, box, {-w / 2.0f, 0.0f, -d / 2.0f}, {w / 2.0f, h, d / 2.0f},
           ColorOf(presents.paper(p % presents.paper_size())));
    AddBox(faces, box, {-0.035f, 0.0f, -d / 2.0f - 0.006f},
           {0.035f, h + 0.008f, d / 2.0f + 0.006f}, ribbon);
    AddBox(faces, box, {-w / 2.0f - 0.006f, 0.0f, -0.035f},
           {w / 2.0f + 0.006f, h + 0.008f, 0.035f}, ribbon);
    AddKnob(faces, box.At(0.0f, h + 0.05f, 0.0f), 0.07f, ribbon);
  }
}

// With its roots, from under the ground to its thin end.
void AddTrunk(std::vector<Face>& faces, const Frame& frame, const Butt& butt,
              float under, float top, float thin, Color bark, Rind rind) {
  constexpr float kSunk = 0.3f;
  constexpr int kSides = 7;
  const int grooves = GroovesOf(butt.girth);
  std::vector<std::vector<Vector3>> rings;
  std::vector<float> heights;
  for (const float height : {-kSunk, 0.5f * butt.girth, 1.7f * butt.girth}) {
    rings.push_back(Around(frame, {0.0f, height - under, 0.0f},
                           FlaredAt(butt, height), kSides, 0.0f));
    heights.push_back(height);
  }
  heights.push_back(top + under);
  rings.push_back(Around(frame, {0.0f, top, 0.0f}, thin, kSides, 0.0f));
  for (std::size_t k = 0; k + 1 < rings.size(); ++k) {
    const Vector3 inside = frame.At(0.0f, rings[k][0].y - frame.origin.y, 0.0f);
    const auto grain = [&](int s, std::size_t ring) {
      return BarkGrain(rind, static_cast<float>(grooves * s) / kSides,
                       heights[ring]);
    };
    for (int s = 0; s < kSides; ++s) {
      const int next = (s + 1) % kSides;
      AddFacing(faces, rings[k][s], rings[k][next], rings[k + 1][next], inside,
                bark, {grain(s, k), grain(s + 1, k), grain(s + 1, k + 1)});
      AddFacing(faces, rings[k][s], rings[k + 1][next], rings[k + 1][s], inside,
                bark, {grain(s, k), grain(s + 1, k + 1), grain(s, k + 1)});
    }
  }
  const std::size_t roots = faces.size();
  AddRoots(faces, butt, bark, rind);
  for (std::size_t k = roots; k < faces.size(); ++k) {
    for (Vector3* at : {&faces[k].a, &faces[k].b, &faces[k].c}) {
      *at = {at->x + frame.origin.x, at->y + frame.origin.y - under,
             at->z + frame.origin.z};
    }
  }
}

}  // namespace

void AddBulb(std::vector<Face>& faces, Vector3 at, float radius, Color color,
             int index) {
  const auto nudge = [](unsigned char channel, int by) {
    return static_cast<unsigned char>(std::clamp(channel + by, 0, 255));
  };
  const Color own = {nudge(color.r, index % 5 - 2),
                     nudge(color.g, (index / 5) % 5 - 2),
                     nudge(color.b, (index / 25) % 5 - 2), kBulb};
  const std::array<Vector3, 6> tips = {
      Vector3{at.x + radius, at.y, at.z},
      Vector3{at.x - radius, at.y, at.z},
      Vector3{at.x, at.y + radius * 1.3f, at.z},
      Vector3{at.x, at.y - radius * 1.3f, at.z},
      Vector3{at.x, at.y, at.z + radius},
      Vector3{at.x, at.y, at.z - radius}};
  for (const int x : {0, 1}) {
    for (const int y : {2, 3}) {
      for (const int z : {4, 5}) {
        AddFacing(faces, tips[x], tips[y], tips[z], at, own);
      }
    }
  }
}

float SprayOf(const world::Fir& fir) {
  return std::clamp(0.28f * fir.radius(), 0.4f, 0.9f);
}

Dressing AddFir(std::vector<Face>& faces, const world::Fir& fir,
                const Frame& frame, float under, float solid, uint32_t seed,
                float lift) {
  const int tiers = static_cast<int>(fir.tiers());
  const int boughs = static_cast<int>(fir.boughs());
  const float bare = fir.bare() + lift;
  const float height = fir.height() + lift;
  const float tier =
      (height - bare) / (0.9f * static_cast<float>(tiers) + 0.8f);
  const Color needles = ColorOf(fir.needles(), kNeedles);
  const Color bark = ColorOf(fir.trunk(), kBark);
  const float girth = std::sqrt(std::max(1.0f, height / kFirstFir));
  Dressing dressing;
  dressing.butt = FirButt(seed, 0.24f * girth, solid);
  AddTrunk(faces, frame, dressing.butt, under, bare + tier, 0.16f * girth, bark,
           RindOf(fir.bark(), Rind::kScaled));
  dressing.top = frame.At(0.0f, height, 0.0f);
  dressing.presents = 0.42f * fir.radius();
  dressing.spread = 0.2f * fir.radius();
  for (int i = 0; i < tiers; ++i) {
    const float share = static_cast<float>(i) / static_cast<float>(tiers);
    const float reach = fir.radius() * (1.0f - 0.8f * share);
    const float rim = bare + 0.9f * tier * static_cast<float>(i);
    const float apex = i + 1 == tiers ? height : rim + 1.7f * tier;
    const float turn = kPi / static_cast<float>(boughs) *
                       (static_cast<float>(i % 2) + 0.3f * Roll(seed, i, 0));
    std::vector<Vector3> edge;
    for (int k = 0; k < 2 * boughs; ++k) {
      const float angle =
          turn + kPi * static_cast<float>(k) / static_cast<float>(boughs);
      const bool tip = k % 2 == 0;
      const float out =
          reach * (tip ? 1.0f - 0.08f * Roll(seed, i * 40 + k, 1) : 0.68f);
      const float y = tip ? rim - 0.15f * tier : rim + 0.22f * tier;
      edge.push_back(frame.At(out * std::cos(angle), y, out * std::sin(angle)));
    }
    const Vector3 top = frame.At(0.0f, apex, 0.0f);
    const Vector3 inside = frame.At(0.0f, rim, 0.0f);
    const Vector3 under = frame.At(0.0f, rim + 0.38f * tier, 0.0f);
    const float tint = 0.96f + 0.08f * Roll(seed, i, 2);
    for (std::size_t k = 0; k < edge.size(); ++k) {
      const Vector3& from = edge[k];
      const Vector3& to = edge[(k + 1) % edge.size()];
      AddFacing(faces, from, to, top, inside,
                Shade(needles, tint * (k % 2 == 0 ? 1.06f : 0.92f)), kHem);
      AddFacing(faces, from, to, under, top, Shade(needles, 0.62f), kHem);
    }
    dressing.tiers.push_back(
        {.middle = top,
         .reach = {reach, 0.0f, reach},
         .belly = apex - rim + 0.15f * tier,
         .turn = turn - std::atan2(frame.right.z, frame.right.x),
         .boughs = boughs,
         .color = Shade(needles, tint)});
    for (int k = 0; k < boughs; ++k) {
      dressing.boughs.push_back({.top = top,
                                 .tip = edge[2 * k],
                                 .inside = inside,
                                 .tier = i,
                                 .round = k});
    }
  }
  return dressing;
}

void AddDecorations(
    std::vector<Face>& faces,
    const google::protobuf::RepeatedPtrField<world::Decoration>& decorations,
    const Dressing& dressing, const Frame& frame, uint32_t seed) {
  for (const world::Decoration& decoration : decorations) {
    switch (decoration.kind_case()) {
      case world::Decoration::kStar: {
        const float size = decoration.star().size();
        const Color color = ColorOf(decoration.star().color(), kStarlit);
        const Vector3 middle =
            Vector3Add(dressing.top, {0.0f, 0.64f * size, 0.0f});
        AddStar(faces, middle, frame.right, frame.ahead, size, color);
        AddStar(faces, middle, frame.ahead, frame.right, size, color);
        break;
      }
      case world::Decoration::kLights:
        AddLights(faces, decoration.lights(), dressing);
        break;
      case world::Decoration::kBaubles:
        AddBaubles(faces, decoration.baubles(), dressing);
        break;
      case world::Decoration::kPresents:
        AddPresents(faces, decoration.presents(), dressing, frame, seed);
        break;
      case world::Decoration::KIND_NOT_SET:
        break;
    }
  }
}

}  // namespace nanommo
