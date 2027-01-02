#include <cmath>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/scenery/castle/parts.h"

namespace nanommo {

Spout AddGargoyle(Masonry& masonry, const Quarry& quarry, Vector3 at, float yaw,
                  float size, bool roofed, uint32_t seed) {
  const auto dice = [seed](int die) { return Dice(seed, 7, die); };
  const Vector3 ahead{std::sin(yaw), 0.0f, std::cos(yaw)};
  const Vector3 right{ahead.z, 0.0f, -ahead.x};
  // In the gargoyle's frame, right, up and ahead, from between the feet.
  const auto spot = [&](float x, float y, float z) {
    return Vector3{at.x + size * (x * right.x + z * ahead.x), at.y + size * y,
                   at.z + size * (x * right.z + z * ahead.z)};
  };
  const auto body = [&](std::initializer_list<Ring> rings, int sides,
                        const Skin& skin) {
    std::vector<Ring> placed;
    for (const Ring& ring : rings) {
      placed.push_back({spot(ring.middle.x, ring.middle.y, ring.middle.z),
                        ring.half_across * size, ring.half_up * size});
    }
    AddLoft(masonry, placed, sides, skin);
  };
  Skin stone = quarry.trim;
  stone.tint = Shade(stone.tint, 0.66f + 0.18f * dice(1));
  stone.shift = {9.0f * dice(2), 5.0f * dice(3)};
  Skin deep = stone;
  deep.tint = Shade(stone.tint, 0.4f);
  // A gaunt one, a heavy one, or something between.
  const float bulk = 0.85f + 0.35f * dice(4);
  const float snout = 0.85f + 0.5f * dice(5);
  const float turn = 0.3f * (dice(6) - 0.5f);
  const float crouch = 0.12f * dice(7);
  const float spread = 0.7f + 0.6f * dice(8);

  // The block it sits on, which runs back into the wall.
  body({{{0, -0.3f, -0.7f}, 0.36f, 0.26f},
        {{0, -0.2f, 0.5f}, 0.38f, 0.2f},
        {{0, -0.1f, 0.78f}, 0.32f, 0.1f}},
       4, stone);

  const float chest = 0.74f - crouch;
  body({{{0, 0.24f, -0.34f}, 0.12f * bulk, 0.13f * bulk},
        {{0, 0.36f, -0.18f}, 0.27f * bulk, 0.28f * bulk},
        {{0, 0.5f, 0.1f}, 0.25f * bulk, 0.27f * bulk},
        {{0, chest, 0.4f}, 0.32f * bulk, 0.33f * bulk},
        {{0, chest + 0.2f, 0.62f}, 0.22f * bulk, 0.24f * bulk},
        {{turn * 0.3f, chest + 0.32f, 0.8f}, 0.17f, 0.19f},
        {{turn * 0.5f, chest + 0.36f, 0.92f}, 0.16f, 0.17f}},
       8, stone);
  const float head = chest + 0.4f;
  // From the skull to the nose, turned a little to one side.
  const auto face = [&](float x, float y, float z) {
    return Vector3{turn * (0.5f + 0.9f * z) + x, head + y, 0.86f + z};
  };
  body({{face(0, 0.02f, 0.0f), 0.17f, 0.17f},
        {face(0, 0.06f, 0.14f), 0.21f, 0.2f},
        {face(0, 0.02f, 0.3f), 0.18f, 0.16f},
        {face(0, -0.03f, 0.42f * snout + 0.04f), 0.115f, 0.1f},
        {face(0, -0.03f, 0.6f * snout + 0.04f), 0.1f, 0.075f},
        {face(0, 0.0f, 0.68f * snout + 0.04f), 0.07f, 0.06f}},
       7, stone);
  // The jaw hangs open, for the water.
  body({{face(0, -0.12f, 0.12f), 0.15f, 0.08f},
        {face(0, -0.23f, 0.34f * snout + 0.03f), 0.105f, 0.045f},
        {face(0, -0.25f, 0.55f * snout + 0.03f), 0.06f, 0.03f}},
       6, stone);
  body({{face(0, -0.1f, 0.2f), 0.09f, 0.06f},
        {face(0, -0.13f, 0.42f * snout), 0.06f, 0.05f}},
       5, deep);
  const auto spike = [&](Vector3 from, Vector3 to, float thick) {
    AddLoft(masonry,
            std::vector<Ring>{
                {spot(from.x, from.y, from.z), thick * size, thick * size},
                {spot(to.x, to.y, to.z), 0.004f * size, 0.004f * size}},
            4, stone);
  };
  for (const float side : {-1.0f, 1.0f}) {
    for (const float along : {0.4f, 0.52f, 0.63f}) {
      const Vector3 root = face(side * 0.07f, -0.08f, along * snout);
      spike(root, {root.x, root.y - 0.07f, root.z}, 0.02f);
    }
    // A brow that hides the eyes, and an ear laid back.
    body({{face(side * 0.05f, 0.17f, 0.3f), 0.05f, 0.04f},
          {face(side * 0.14f, 0.2f, 0.22f), 0.06f, 0.05f},
          {face(side * 0.2f, 0.17f, 0.1f), 0.03f, 0.03f}},
         4, stone);
    body({{face(side * 0.115f, 0.1f, 0.26f), 0.035f, 0.035f},
          {face(side * 0.135f, 0.1f, 0.3f), 0.02f, 0.02f}},
         4, deep);
    const Vector3 ear = face(side * 0.17f, 0.1f, 0.04f);
    spike(ear, {ear.x + side * 0.2f, ear.y + 0.16f, ear.z - 0.18f}, 0.06f);
    if (dice(9) < 0.75f) {
      const float curl = dice(10) < 0.5f ? 0.1f : 0.3f;
      body({{face(side * 0.1f, 0.18f, 0.12f), 0.055f, 0.055f},
            {face(side * 0.19f, 0.34f, 0.02f), 0.045f, 0.045f},
            {face(side * 0.24f, 0.44f, -0.14f), 0.03f, 0.03f},
            {face(side * 0.2f, 0.44f + curl, -0.28f + curl), 0.006f, 0.006f}},
           5, stone);
    }
    // Forelegs braced on the edge.
    body({{{side * 0.24f * bulk, chest, 0.42f}, 0.13f, 0.17f},
          {{side * 0.34f, 0.4f, 0.4f}, 0.095f, 0.1f},
          {{side * 0.32f, 0.2f, 0.56f}, 0.07f, 0.075f},
          {{side * 0.29f, 0.02f, 0.66f}, 0.065f, 0.06f},
          {{side * 0.29f, -0.06f, 0.82f}, 0.085f, 0.045f}},
         6, stone);
    // Haunches, with the knees up by the sides.
    body({{{side * 0.22f, 0.34f, -0.22f}, 0.16f, 0.2f},
          {{side * 0.36f, 0.44f, 0.04f}, 0.15f, 0.2f},
          {{side * 0.41f, 0.44f, 0.28f}, 0.1f, 0.12f},
          {{side * 0.4f, 0.2f, 0.12f}, 0.07f, 0.08f},
          {{side * 0.38f, 0.02f, 0.06f}, 0.06f, 0.06f},
          {{side * 0.38f, -0.04f, 0.32f}, 0.08f, 0.045f}},
         6, stone);
    for (const float claw : {-0.055f, 0.0f, 0.055f}) {
      spike({side * 0.29f + claw, -0.05f, 0.84f},
            {side * 0.29f + 1.5f * claw, -0.16f, 0.94f}, 0.024f);
      spike({side * 0.38f + claw, -0.03f, 0.34f},
            {side * 0.38f + 1.4f * claw, -0.1f, 0.43f}, 0.02f);
    }
    // A bat's wing, half open: an arm, three fingers and the skin between.
    const Vector3 root{side * 0.16f * bulk, chest + 0.2f, 0.26f};
    // Under a roof, spread to the sides in place of over it.
    const float lift = roofed ? -0.62f : 0.0f;
    const float wide = roofed ? 0.3f : 0.0f;
    const float ahead_by = roofed ? 0.24f : 0.0f;
    const Vector3 wrist{side * (0.3f + 0.34f * spread + wide),
                        chest + 0.86f + lift, -0.06f + ahead_by};
    const Vector3 tips[] = {
        {side * (0.5f + 0.52f * spread + 1.4f * wide), chest + 0.98f + lift,
         -0.62f + 1.6f * ahead_by},
        {side * (0.42f + 0.44f * spread + wide), chest + 0.42f + 0.8f * lift,
         -0.8f + 1.6f * ahead_by},
        {side * (0.28f + 0.3f * spread), chest - 0.08f, -0.72f},
        {side * 0.16f, chest - 0.28f, -0.34f}};
    const auto bone = [&](Vector3 from, Vector3 to, float thick) {
      AddLoft(masonry,
              std::vector<Ring>{
                  {spot(from.x, from.y, from.z), thick * size, thick * size},
                  {spot(to.x, to.y, to.z), 0.4f * thick * size,
                   0.4f * thick * size}},
              5, stone);
    };
    bone(root, wrist, 0.075f);
    spike(wrist, {wrist.x, wrist.y + 0.2f, wrist.z + 0.05f}, 0.035f);
    for (int finger = 0; finger < 3; ++finger) {
      bone(wrist, tips[finger], 0.045f);
    }
    for (int finger = 0; finger < 3; ++finger) {
      const Vector3 from = finger < 2 ? wrist : root;
      const Vector3 a = tips[finger];
      const Vector3 b = tips[finger + 1];
      // Drawn in between the fingers, as skin hangs.
      const Vector3 hang = Vector3Lerp(Vector3Lerp(a, b, 0.5f), wrist, 0.22f);
      for (const float way : {-1.0f, 1.0f}) {
        const Vector3 out{right.x * way, 0.0f, right.z * way};
        const auto skin = [&](Vector3 p) {
          return Vector3Add(spot(p.x, p.y, p.z),
                            Vector3Scale(out, 0.012f * size));
        };
        Skin web = stone;
        web.tint = Shade(stone.tint, 0.86f);
        masonry.AddFlat(skin(from), skin(a), skin(hang), out, web);
        masonry.AddFlat(skin(from), skin(hang), skin(b), out, web);
        if (finger == 2) {
          masonry.AddFlat(skin(wrist), skin(a), skin(root), out, web);
        }
      }
    }
  }
  // Fins down the back, and a tail round the feet.
  for (int k = 0; k < 6; ++k) {
    const float share = static_cast<float>(k) / 5.0f;
    const float z = std::lerp(0.78f, -0.22f, share);
    const float y =
        std::lerp(chest + 0.48f, 0.58f, share) + 0.06f * std::sin(share * PI);
    spike({0.0f, y - 0.06f, z}, {0.0f, y + 0.16f, z - 0.12f}, 0.05f);
  }
  const float curl = dice(11) < 0.5f ? -1.0f : 1.0f;
  body({{{0.0f, 0.24f, -0.32f}, 0.09f, 0.1f},
        {{curl * 0.2f, 0.08f, -0.48f}, 0.065f, 0.065f},
        {{curl * 0.46f, 0.04f, -0.36f}, 0.05f, 0.05f},
        {{curl * 0.58f, 0.0f, -0.08f}, 0.035f, 0.035f},
        {{curl * 0.56f, 0.02f, 0.14f}, 0.05f, 0.03f},
        {{curl * 0.54f, 0.04f, 0.26f}, 0.005f, 0.005f}},
       5, stone);
  const Vector3 mouth = face(0.0f, -0.16f, 0.52f * snout);
  return {.at = spot(mouth.x, mouth.y, mouth.z), .way = ahead};
}

}  // namespace nanommo
