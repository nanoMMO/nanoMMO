#include "client/scenery/castle/devices.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/render/steps.h"
#include "client/scenery/castle/masonry.h"

namespace nanommo {

namespace {

constexpr float kBowl = 0.98f;
constexpr float kPostThick = 0.11f;

}  // namespace

void AddBrazier(Works& works, const Quarry& quarry, Vector3 foot) {
  for (int leg = 0; leg < 3; ++leg) {
    const float turn = 2.0f * PI * static_cast<float>(leg) / 3.0f + 0.5f;
    const Vector3 way{std::cos(turn), 0.0f, std::sin(turn)};
    const auto at = [&](float out, float up) {
      return Vector3{foot.x + way.x * out, foot.y + up, foot.z + way.z * out};
    };
    AddBeam(works.main, at(0.44f, 0.0f), at(0.2f, 0.5f), 0.035f, 0.035f,
            quarry.iron);
    AddBeam(works.main, at(0.2f, 0.5f), at(0.4f, kBowl), 0.03f, 0.03f,
            quarry.iron);
  }
  AddLathe(works.main, foot,
           std::vector<Vector2>{{0.21f, 0.46f},
                                {0.24f, 0.5f},
                                {0.21f, 0.54f},
                                {0.18f, 0.5f},
                                {0.21f, 0.46f}},
           9, false, quarry.iron);
  AddLathe(works.main, foot,
           std::vector<Vector2>{{0.0f, 0.68f},
                                {0.26f, 0.72f},
                                {0.44f, 0.9f},
                                {0.5f, 1.06f},
                                {0.54f, 1.1f},
                                {0.5f, 1.12f},
                                {0.44f, 1.05f},
                                {0.36f, 0.99f}},
           11, false, quarry.iron);
  Skin coal = quarry.plain;
  coal.tint = {38, 32, 32, 255};
  AddLathe(works.main, foot,
           std::vector<Vector2>{{0.46f, 1.0f}, {0.24f, 1.07f}, {0.0f, 1.1f}}, 9,
           false, coal);
  for (int k = 0; k < 7; ++k) {
    const float turn = 2.4f * static_cast<float>(k);
    const float out = 0.05f * static_cast<float>(k);
    AddBox(works.main,
           {foot.x + out * std::cos(turn), foot.y + 1.1f,
            foot.z + out * std::sin(turn)},
           {0.07f, 0.05f, 0.06f}, turn, coal);
  }
}

void AddBrazierFire(Works& works, const Quarry& quarry, Vector3 foot) {
  AddFlame(works, quarry, {foot.x, foot.y + 1.04f, foot.z}, 1.05f, 0.62f);
  for (int k = 0; k < 5; ++k) {
    const float turn = 2.0f * PI * static_cast<float>(k) / 5.0f;
    AddFlame(works, quarry,
             {foot.x + 0.26f * std::cos(turn), foot.y + 1.03f,
              foot.z + 0.26f * std::sin(turn)},
             0.55f + 0.2f * Dice(7, k, 1), 0.36f);
  }
}

Lamp BrazierLamp(Vector3 foot) {
  return {.at = {foot.x, foot.y + 1.9f, foot.z}, .reach = 12.0f, .power = 1.1f};
}

float BellHangs(float size) { return std::max(size + 0.75f, 1.7f); }

void AddBellFrame(Works& works, const Quarry& quarry, Vector3 foot,
                  float size) {
  const float half = 0.52f * size + 0.26f;
  const float tall = BellHangs(size) + 0.12f;
  for (const float side : {-1.0f, 1.0f}) {
    const float x = foot.x + side * half;
    AddBox(works.main, {x, foot.y + tall / 2.0f, foot.z},
           {kPostThick, tall / 2.0f, kPostThick}, 0.0f, quarry.wood);
    AddBox(works.main, {x, foot.y + 0.09f, foot.z}, {0.15f, 0.09f, 0.52f}, 0.0f,
           quarry.wood);
    for (const float way : {-1.0f, 1.0f}) {
      AddBeam(works.main, {x, foot.y + 0.14f, foot.z + 0.46f * way},
              {x, foot.y + 0.62f * tall, foot.z}, 0.05f, 0.05f, quarry.wood);
    }
    AddBox(works.fine, {x, foot.y + tall - 0.12f, foot.z},
           {kPostThick + 0.02f, 0.05f, kPostThick + 0.02f}, 0.0f, quarry.iron);
  }
  AddBox(works.main, {foot.x, foot.y + tall + 0.1f, foot.z},
         {half + 0.3f, 0.12f, 0.13f}, 0.0f, quarry.wood);
}

void AddBell(Works& works, const Quarry& quarry, float size) {
  Skin bronze = quarry.gold;
  bronze.tint = Shade(bronze.tint, 0.72f);
  const float r = 0.46f * size;
  const auto at = [size](float share) { return -share * size; };
  AddLathe(works.main, {0.0f, 0.0f, 0.0f},
           std::vector<Vector2>{{0.8f * r, at(0.93f)},
                                {0.94f * r, at(1.0f)},
                                {r, at(0.97f)},
                                {0.8f * r, at(0.78f)},
                                {0.62f * r, at(0.5f)},
                                {0.54f * r, at(0.24f)},
                                {0.34f * r, at(0.1f)},
                                {0.0f, at(0.07f)}},
           16, false, bronze);
  // From inside.
  AddLathe(works.main, {0.0f, 0.0f, 0.0f},
           std::vector<Vector2>{
               {0.0f, at(0.2f)}, {0.42f * r, at(0.3f)}, {0.8f * r, at(0.93f)}},
           12, true, quarry.dark);
  AddBox(works.main, {0.0f, at(0.03f), 0.0f}, {0.05f, 0.05f * size, 0.05f},
         0.0f, quarry.iron);
  AddBeam(works.main, {0.0f, at(0.2f), 0.0f}, {0.0f, at(0.98f), 0.0f}, 0.025f,
          0.025f, quarry.iron);
  AddLathe(works.main, {0.0f, at(1.06f), 0.0f},
           std::vector<Vector2>{
               {0.0f, 0.0f}, {0.1f * size, 0.06f * size}, {0.0f, 0.13f * size}},
           7, false, quarry.iron);
}

float GrilleLift(const Doorway& door) {
  return std::max(door.top - door.sill - 0.42f, 0.0f);
}

void AddGrille(Works& works, const Quarry& quarry, const Doorway& door) {
  const Vector3 along =
      door.along_x ? Vector3{0.0f, 0.0f, 1.0f} : Vector3{1.0f, 0.0f, 0.0f};
  const auto at = [&](float u, float v) {
    return Vector3{door.x + along.x * u, door.sill + v, door.z + along.z * u};
  };
  const float tall = door.top - door.sill + 0.25f;
  for (const float u : Steps(-door.half + 0.16f, door.half, 0.4f)) {
    AddBeam(works.main, at(u, 0.2f), at(u, tall), 0.05f, 0.05f, quarry.iron);
    AddLathe(works.main, at(u, 0.0f),
             std::vector<Vector2>{{0.0f, 0.0f}, {0.075f, 0.24f}}, 5, false,
             quarry.iron);
  }
  for (const float up : Steps(0.45f, tall, 0.5f)) {
    AddBeam(works.main, at(-door.half, up), at(door.half, up), 0.04f, 0.055f,
            quarry.iron);
  }
}

}  // namespace nanommo
