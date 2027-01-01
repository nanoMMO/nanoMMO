#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/scenery/castle/parts.h"

namespace nanommo {

namespace {

// In meters from the middle of its foot, with x to its right and z ahead.
//
//       _|__|_       chimney breast with the arms
//     _/______\_     mantel
//    ||  /--\  ||
//    || /  ( \ ||    arch between two columns, round one fire on logs
//    ||_|_/_)|_||
//   /____________\   hearthstone
//
class HearthBuilder {
 public:
  HearthBuilder(Works& works, const Quarry& quarry,
                const CastleFitting& fitting, Vector3 foot, float yaw,
                std::vector<Lamp>& lamps, uint32_t seed)
      : works_(works),
        main_(works.main),
        quarry_(quarry),
        lamps_(lamps),
        seed_(seed),
        foot_(foot),
        right_{std::cos(yaw), 0.0f, -std::sin(yaw)},
        ahead_{std::sin(yaw), 0.0f, std::cos(yaw)},
        yaw_(yaw),
        w_(fitting.width / 2.0f),
        d_(fitting.depth / 2.0f),
        h_(fitting.height),
        mantel_(0.56f * h_),
        pier_(0.15f * w_ + 0.1f),
        opening_{.half = w_ - 2.0f * pier_ - 0.06f,
                 .sill = foot.y + kStep,
                 .spring = foot.y + 0.3f * h_,
                 .top = foot.y + 0.47f * h_} {
    soot_ = quarry.blocks;
    for (Color* tone : {&soot_.stone, &soot_.warm, &soot_.cool}) {
      *tone = ColorLerp(Shade(*tone, 0.46f), {58, 40, 32, 255}, 0.4f);
    }
    soot_.mortar = {26, 20, 18, 255};
    soot_.wide = 0.6f;
    soot_.tall = 0.3f;
    dressed_ = quarry.stones;
    dressed_.wide = 0.9f;
    dressed_.tall = 0.42f;
  }

  void Build() {
    Box(0.0f, kStep / 2.0f, 0.0f, w_, kStep / 2.0f, d_, quarry_.trim);
    AddFront();
    AddChamber();
    for (const float side : {-1.0f, 1.0f}) {
      AddColumn(side);
    }
    AddMantel();
    AddBreast();
    AddArms();
    AddFire();
  }

 private:
  static constexpr float kStep = 0.14f;

  Vector3 At(float x, float y, float z) const {
    return {foot_.x + x * right_.x + z * ahead_.x, foot_.y + y,
            foot_.z + x * right_.z + z * ahead_.z};
  }

  // `u` to its right, over the sea and out toward the room.
  WallFrame Front(float z) const {
    Vector3 origin = At(0.0f, 0.0f, z);
    origin.y = 0.0f;
    return WallFrame::Flat(origin, right_, ahead_);
  }

  void Box(float x, float y, float z, float hx, float hy, float hz,
           const Skin& skin) {
    AddBox(main_, At(x, y, z), {hx, hy, hz}, yaw_, skin);
  }

  float front() const { return d_ - 0.3f; }

  void AddFront() {
    const float edge = w_ - 0.1f;
    const WallFrame face = Front(front());
    AddStones(main_, face,
              {.u0 = -edge,
               .u1 = edge,
               .v0 = foot_.y + kStep,
               .v1 = foot_.y + mantel_,
               .gaps = {opening_}},
              dressed_, {}, seed_);
    for (const float side : {-1.0f, 1.0f}) {
      const Vector3 out = Vector3Scale(right_, side);
      Vector3 from = At(side * edge, 0.0f, -d_);
      from.y = 0.0f;
      AddStones(main_, WallFrame::Flat(from, ahead_, out),
                {.u0 = 0.0f,
                 .u1 = front() + d_,
                 .v0 = foot_.y + kStep,
                 .v1 = foot_.y + mantel_},
                dressed_, {}, seed_ + (side > 0.0f ? 1u : 2u));
    }
    // The arch, in rings that step in to the fire.
    AddMould(main_, face, opening_.Outline(), false,
             std::vector<Vector2>{{-0.03f, -0.2f},
                                  {-0.03f, 0.04f},
                                  {0.05f, 0.1f},
                                  {0.12f, 0.05f},
                                  {0.19f, 0.16f},
                                  {0.29f, 0.16f},
                                  {0.34f, 0.0f}},
             quarry_.plain);
    // Its keystone.
    const float top = opening_.top - foot_.y;
    AddLoft(main_,
            std::vector<Ring>{
                {At(0.0f, top - 0.12f, front() + 0.12f), 0.09f, 0.1f},
                {At(0.0f, top + 0.2f, front() + 0.16f), 0.15f, 0.12f},
                {At(0.0f, top + 0.46f, front() + 0.12f), 0.17f, 0.12f}},
            4, quarry_.plain);
  }

  // The back and the cheeks, black from the smoke.
  void AddChamber() {
    const float back = -d_ + 0.06f;
    const float half = opening_.half + 0.02f;
    const float low = foot_.y + kStep;
    const float high = opening_.top + 0.05f;
    const Skin dim{.foot = 1.0f, .head = 0.4f};
    AddStones(main_, Front(back),
              {.u0 = -half, .u1 = half, .v0 = low, .v1 = high}, soot_, dim,
              seed_ + 3);
    for (const float side : {-1.0f, 1.0f}) {
      Vector3 from = At(side * half, 0.0f, back);
      from.y = 0.0f;
      AddStones(main_,
                WallFrame::Flat(from, ahead_, Vector3Scale(right_, -side)),
                {.u0 = 0.0f, .u1 = front() - back, .v0 = low, .v1 = high},
                soot_, dim, seed_ + (side > 0.0f ? 4u : 5u));
    }
    Skin bed = quarry_.plain;
    bed.tint = {44, 34, 30, 255};
    Box(0.0f, kStep + 0.02f, 0.5f * (back + front()), half, 0.03f,
        0.5f * (front() - back), bed);
  }

  void AddColumn(float side) {
    const float x = side * (w_ - pier_ - 0.02f);
    const float z = d_ - 0.24f;
    const float r = std::min(0.62f * pier_, 0.2f);
    const float top = mantel_ - 0.3f;
    Box(x, kStep + 0.11f, z, r + 0.09f, 0.11f, r + 0.03f, quarry_.plain);
    AddLathe(main_, At(x, kStep + 0.22f, z),
             std::vector<Vector2>{{1.5f * r, 0.0f},
                                  {1.55f * r, 0.06f},
                                  {1.2f * r, 0.12f},
                                  {1.28f * r, 0.17f},
                                  {r, 0.22f}},
             14, true, quarry_.plain);
    AddShaft(main_, At(x, 0.0f, z),
             std::vector<Vector2>{{r, kStep + 0.44f}, {0.94f * r, top - 0.3f}},
             dressed_, seed_ + (side > 0.0f ? 6u : 7u));
    // A ring half way up, and a capital that opens like a bud.
    const float middle = 0.5f * (kStep + top);
    AddLathe(
        main_, At(x, middle, z),
        std::vector<Vector2>{
            {r, -0.08f}, {1.32f * r, -0.03f}, {1.32f * r, 0.03f}, {r, 0.08f}},
        14, true, quarry_.gold);
    AddLathe(main_, At(x, top - 0.32f, z),
             std::vector<Vector2>{{r, 0.0f},
                                  {1.25f * r, 0.03f},
                                  {1.05f * r, 0.07f},
                                  {1.15f * r, 0.16f},
                                  {1.75f * r, 0.3f}},
             14, true, quarry_.plain);
    Box(x, top + 0.03f, z, 1.6f * r + 0.05f, 0.05f, 1.2f * r, quarry_.plain);
  }

  void AddMantel() {
    // Each course reaches out over the one below it.
    struct Course {
      float tall;
      float out;
    };
    float y = mantel_ - 0.24f;
    for (const Course& course : {Course{0.1f, -0.06f}, Course{0.08f, 0.0f},
                                 Course{0.16f, 0.06f}, Course{0.07f, 0.13f}}) {
      Box(0.0f, y + course.tall / 2.0f, 0.5f * course.out - 0.02f,
          w_ + course.out, course.tall / 2.0f, d_ + 0.5f * course.out - 0.02f,
          quarry_.plain);
      y += course.tall;
    }
    shelf_ = y;
    AddPinnacles();
    // Candles beside the pinnacles.
    for (const float side : {-1.0f, 1.0f}) {
      for (int k = 0; k < 3; ++k) {
        const float x = side * (w_ - 0.55f - 0.17f * static_cast<float>(k));
        const float tall =
            std::lerp(0.16f, 0.4f, Dice(seed_, k, side > 0 ? 21 : 22));
        const Vector3 at = At(x, shelf_, d_ - 0.12f);
        Skin wax = quarry_.plain;
        wax.tint = {226, 212, 180, 255};
        AddLathe(
            works_.fine, at,
            std::vector<Vector2>{{0.09f, 0.0f}, {0.1f, 0.02f}, {0.04f, 0.03f}},
            8, true, quarry_.gold);
        AddLathe(
            main_, at,
            std::vector<Vector2>{{0.042f, 0.02f}, {0.036f, tall}, {0.0f, tall}},
            7, true, wax);
        AddFlame(works_, quarry_, {at.x, at.y + tall, at.z}, 0.16f, 0.065f);
      }
    }
  }

  // At both ends of the shelf, with a gilded bud on top.
  void AddPinnacles() {
    const float tall = 0.42f * (h_ - shelf_);
    const float r = 0.13f;
    const float z = d_ - 0.2f;
    for (const float side : {-1.0f, 1.0f}) {
      const float x = side * (w_ - 0.12f);
      Box(x, shelf_ + 0.18f * tall, z, r, 0.18f * tall, r, quarry_.plain);
      Box(x, shelf_ + 0.38f * tall, z, 1.3f * r, 0.03f, 1.3f * r,
          quarry_.plain);
      AddLathe(main_, At(x, shelf_ + 0.41f * tall, z),
               std::vector<Vector2>{{1.1f * r, 0.0f},
                                    {0.62f * r, 0.12f * tall},
                                    {0.2f * r, 0.5f * tall}},
               8, false, quarry_.plain);
      AddLathe(
          main_, At(x, shelf_ + 0.9f * tall, z),
          std::vector<Vector2>{
              {0.0f, 0.0f}, {0.5f * r, 0.04f}, {0.42f * r, 0.1f}, {0.0f, 0.2f}},
          8, true, quarry_.gold);
    }
  }

  float Tapers(float y) const {
    const float share = std::clamp((y - shelf_) / (h_ - shelf_), 0.0f, 1.0f);
    return 1.0f - 0.26f * share * share * (3.0f - 2.0f * share);
  }

  // The front leans back to the wall as it goes up, in courses.
  void AddBreast() {
    const float high = h_ - 0.3f;
    const float deep = d_ + front() - 0.12f;
    const int courses =
        std::max(2, static_cast<int>(std::round((high - shelf_) / 0.4f)));
    for (int k = 0; k < courses; ++k) {
      const auto level = [&](int course) {
        return std::lerp(
            shelf_, high,
            static_cast<float>(course) / static_cast<float>(courses));
      };
      const float low = level(k);
      const float up = level(k + 1);
      const float by = Tapers(low);
      const float half = (w_ - 0.16f) * by;
      const float z = -d_ + deep * by;
      const Skin top{};
      const FaceShape face{
          .u0 = -half, .u1 = half, .v0 = foot_.y + low, .v1 = foot_.y + up};
      Dressed course = dressed_;
      course.tall = up - low;
      AddStones(main_, Front(z), face, course, top,
                seed_ + 11u * static_cast<uint32_t>(k + 1));
      for (const float side : {-1.0f, 1.0f}) {
        Vector3 from = At(side * half, 0.0f, -d_);
        from.y = 0.0f;
        AddStones(
            main_, WallFrame::Flat(from, ahead_, Vector3Scale(right_, side)),
            {.u0 = 0.0f, .u1 = z + d_, .v0 = foot_.y + low, .v1 = foot_.y + up},
            course, top,
            seed_ + 11u * static_cast<uint32_t>(k + 1) +
                (side > 0.0f ? 3u : 5u));
      }
      main_.AddFlat(At(-half, up, -d_), At(half, up, -d_), At(half, up, z),
                    At(-half, up, z), {0.0f, 1.0f, 0.0f}, quarry_.plain);
    }
    // A crown of small battlements.
    const float by = Tapers(high);
    const float half = (w_ - 0.16f) * by;
    const float z = -d_ + deep * by;
    Box(0.0f, high + 0.05f, 0.5f * (z - d_) + 0.03f, half + 0.08f, 0.05f,
        0.5f * (z + d_) + 0.05f, quarry_.plain);
    const int teeth = std::max(3, static_cast<int>(std::round(half / 0.24f)));
    for (int k = 0; k < teeth; ++k) {
      const float x =
          std::lerp(-half, half,
                    (static_cast<float>(k) + 0.5f) / static_cast<float>(teeth));
      Box(x, high + 0.2f, z - 0.05f,
          0.3f * 2.0f * half / static_cast<float>(teeth), 0.1f, 0.09f,
          quarry_.plain);
    }
  }

  // A shield with the crescent over a flame, which is the sign of Candlemere.
  void AddArms() {
    const float room = h_ - 0.3f - shelf_;
    const float tall = 0.42f * room;
    const float middle = shelf_ + 0.52f * room;
    if (tall < 0.25f) {
      return;
    }
    const float z = -d_ + (d_ + front() - 0.12f) * Tapers(shelf_) + 0.09f;
    const auto shield = [&](float by, float out, const Skin& skin) {
      std::vector<Vector2> outline;
      constexpr int kArc = 8;
      for (int k = 0; k <= kArc; ++k) {
        const float t = static_cast<float>(k) / kArc;
        outline.push_back(
            {0.82f * (1.0f - t * t), std::lerp(0.25f, -1.05f, t)});
      }
      for (int k = 0; k < static_cast<int>(outline.size()); ++k) {
        const Vector2 a = k > 0 ? outline[k - 1] : Vector2{0.82f, 0.95f};
        const Vector2 b = outline[k];
        const auto at = [&](float x, float y) {
          return At(by * tall * x, middle + by * tall * y, z + out);
        };
        main_.AddFlat(at(-a.x, a.y), at(a.x, a.y), at(b.x, b.y), at(-b.x, b.y),
                      ahead_, skin);
        for (const float side : {-1.0f, 1.0f}) {
          const auto back = [&](Vector2 p) {
            return At(side * by * tall * p.x, middle + by * tall * p.y,
                      z - 0.3f);
          };
          main_.AddFlat(at(side * a.x, a.y), at(side * b.x, b.y), back(b),
                        back(a), Vector3Scale(right_, side), skin);
        }
      }
      main_.AddFlat(
          At(-0.82f * by * tall, middle + 0.95f * by * tall, z + out),
          At(0.82f * by * tall, middle + 0.95f * by * tall, z + out),
          At(0.82f * by * tall, middle + 0.95f * by * tall, z - 0.3f),
          At(-0.82f * by * tall, middle + 0.95f * by * tall, z - 0.3f),
          {0.0f, 1.0f, 0.0f}, skin);
    };
    shield(1.0f, 0.0f, quarry_.gold);
    shield(0.88f, 0.03f, quarry_.cloth);
    const float out = z + 0.05f;
    constexpr int kArc = 12;
    const auto moon = [&](int step, bool outer) {
      const float angle =
          PI * (0.97f + 1.06f * static_cast<float>(step) / kArc);
      const float r = (outer ? 0.52f : 0.42f) * tall;
      return At(r * std::cos(angle),
                middle + r * std::sin(angle) + (outer ? 0.0f : 0.09f * tall),
                out);
    };
    for (int k = 0; k < kArc; ++k) {
      main_.AddFlat(moon(k, true), moon(k + 1, true), moon(k + 1, false),
                    moon(k, false), ahead_, quarry_.gold);
    }
    const std::vector<Vector2> flame = {{0.0f, -0.22f},
                                        {0.14f, -0.08f},
                                        {0.16f, 0.1f},
                                        {0.07f, 0.34f},
                                        {0.0f, 0.62f}};
    for (std::size_t k = 0; k + 1 < flame.size(); ++k) {
      const auto at = [&](float side, const Vector2& p) {
        return At(side * p.x * tall, middle + p.y * tall, out);
      };
      main_.AddFlat(at(-1.0f, flame[k]), at(1.0f, flame[k]),
                    at(1.0f, flame[k + 1]), at(-1.0f, flame[k + 1]), ahead_,
                    quarry_.gold);
    }
  }

  void AddFire() {
    const float middle = 0.5f * (front() - d_) - 0.02f;
    const float reach = 0.62f * opening_.half;
    const float thick = std::clamp(0.075f * w_, 0.09f, 0.2f);
    const float floor = kStep + 0.05f;
    // Iron dogs that hold the logs.
    for (const float side : {-1.0f, 1.0f}) {
      const float x = side * 0.8f * reach;
      AddBeam(main_, At(x, floor + 0.08f, middle - 0.25f),
              At(x, floor + 0.08f, front() - 0.02f), 0.03f, 0.03f,
              quarry_.iron);
      AddBeam(main_, At(x, floor, front() - 0.02f),
              At(x, floor + 0.62f, front() - 0.02f), 0.035f, 0.035f,
              quarry_.iron);
      const Vector3 knob = At(x, floor + 0.6f, front() - 0.02f);
      AddLathe(main_, knob,
               std::vector<Vector2>{{0.0f, 0.0f},
                                    {0.07f, 0.04f},
                                    {0.09f, 0.1f},
                                    {0.06f, 0.17f},
                                    {0.0f, 0.2f}},
               8, true, quarry_.gold);
    }
    // Embers.
    for (int k = 0; k < 14; ++k) {
      const float x = 1.1f * reach * (2.0f * Dice(seed_, k, 31) - 1.0f);
      const float size = std::lerp(0.05f, 0.12f, Dice(seed_, k, 32));
      const Vector3 at =
          At(x, floor, middle + 0.24f * (Dice(seed_, k, 33) - 0.2f));
      AddLathe(
          main_, at,
          std::vector<Vector2>{
              {size, 0.0f}, {0.7f * size, 0.7f * size}, {0.0f, 0.8f * size}},
          5, false,
          {.stuff = Stuff::kFlame,
           .tint =
               k % 3 == 0 ? Color{255, 120, 40, 255} : Color{190, 52, 22, 255},
           .shift = {0.5f, 0.8f}});
    }
    // Round logs, two under one.
    Skin bark = quarry_.wood;
    bark.tint = Shade(bark.tint, 0.62f);
    for (int k = 0; k < 3; ++k) {
      const bool top = k == 2;
      const float tilt = 0.07f * (Dice(seed_, k, 34) - 0.5f);
      const float y = floor + 0.1f + thick + (top ? 1.6f * thick : 0.0f);
      const float z = middle + (top      ? 0.02f
                                : k == 0 ? 0.95f * thick
                                         : -0.95f * thick);
      const float long_ = reach * (top ? 0.82f : 1.0f);
      std::vector<Ring> rings;
      for (const float share : {-1.0f, -0.4f, 0.3f, 1.0f}) {
        const float r =
            thick *
            std::lerp(0.88f, 1.06f,
                      Dice(seed_, k, 35 + static_cast<int>(4.0f * share)));
        rings.push_back({At(share * long_, y + share * tilt, z), r, r});
      }
      AddLoft(main_, rings, 9, bark);
    }
    const float tall = 0.86f * (opening_.top - foot_.y - floor);
    works_.fires.push_back({.at = At(0.0f, floor + 0.12f, middle + 0.06f),
                            .tall = tall,
                            .wide = 0.86f * reach});
    lamps_.push_back({.at = At(0.0f, floor + 0.55f * tall, middle + 0.18f),
                      .reach = 3.0f + 0.4f * h_,
                      .power = 1.3f});
    lamps_.push_back({.at = At(0.0f, 0.3f * h_, d_ + 1.3f),
                      .reach = 10.0f + 0.7f * h_,
                      .power = 1.25f});
  }

  Works& works_;
  Masonry& main_;
  const Quarry& quarry_;
  std::vector<Lamp>& lamps_;
  uint32_t seed_;
  Vector3 foot_;
  Vector3 right_;
  Vector3 ahead_;
  float yaw_;
  float w_;
  float d_;
  float h_;
  // Heights from its foot, of the mantel and of the top of its shelf.
  float mantel_;
  float shelf_ = 0.0f;
  float pier_;
  Gap opening_;
  Dressed soot_;
  Dressed dressed_;
};

}  // namespace

void AddFireplace(Works& works, const Quarry& quarry,
                  const CastleFitting& fitting, Vector3 foot, float yaw,
                  std::vector<Lamp>& lamps, uint32_t seed) {
  HearthBuilder(works, quarry, fitting, foot, yaw, lamps, seed).Build();
}

}  // namespace nanommo
