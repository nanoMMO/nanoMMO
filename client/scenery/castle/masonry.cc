#include "client/scenery/castle/masonry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/render/triangles.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kApart = 1e-3f;
constexpr int kArchStops = 6;

void Settle(std::vector<float>& stops) {
  std::ranges::sort(stops);
  const auto repeated = std::ranges::unique(
      stops, [](float a, float b) { return b - a < kApart; });
  stops.erase(repeated.begin(), repeated.end());
}

// By the axis a face looks along the most.
Vector2 Unrolled(Vector3 at, Vector3 out) {
  if (std::abs(out.y) > 0.75f) {
    return {at.x, at.z};
  }
  const Vector3 along = Vector3Normalize({out.z, 0.0f, -out.x});
  return {at.x * along.x + at.z * along.z, at.y};
}

}  // namespace

float Dice(uint32_t seed, int i, int die) {
  return static_cast<float>(Hash(seed, i, die) & 0xffffff) / 16777215.0f;
}

void Masonry::Push(const Corner& corner, unsigned char stuff) {
  positions_.insert(positions_.end(), {corner.at.x, corner.at.y, corner.at.z});
  normals_.insert(normals_.end(),
                  {corner.normal.x, corner.normal.y, corner.normal.z});
  uvs_.insert(uvs_.end(), {corner.uv.x, corner.uv.y});
  light_.insert(light_.end(), {1.0f, 0.0f});
  colors_.insert(colors_.end(),
                 {corner.tint.r, corner.tint.g, corner.tint.b, stuff});
}

void Masonry::Add(const Corner& a, const Corner& b, const Corner& c,
                  Stuff stuff) {
  const Vector3 across = Vector3CrossProduct(Vector3Subtract(b.at, a.at),
                                             Vector3Subtract(c.at, a.at));
  if (Vector3LengthSqr(across) < 1e-12f) {
    return;
  }
  const Vector3 out = Vector3Add(Vector3Add(a.normal, b.normal), c.normal);
  // Eight apart, which the shader rounds back.
  const auto code = static_cast<unsigned char>(8 * static_cast<int>(stuff) + 4);
  const bool turned = Vector3DotProduct(across, out) < 0.0f;
  Push(a, code);
  Push(turned ? c : b, code);
  Push(turned ? b : c, code);
}

void Masonry::Add(const Corner& a, const Corner& b, const Corner& c,
                  const Corner& d, Stuff stuff) {
  Add(a, b, c, stuff);
  Add(a, c, d, stuff);
}

void Masonry::AddFlat(Vector3 a, Vector3 b, Vector3 c, Vector3 out,
                      const Skin& skin) {
  Vector3 normal = Vector3Normalize(
      Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
  if (Vector3DotProduct(normal, out) < 0.0f) {
    normal = Vector3Negate(normal);
  }
  const auto corner = [&](Vector3 at) {
    return Corner{at, normal, Vector2Add(Unrolled(at, normal), skin.shift),
                  skin.tint};
  };
  Add(corner(a), corner(b), corner(c), skin.stuff);
}

void Masonry::AddFlat(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 out,
                      const Skin& skin) {
  AddFlat(a, b, c, out, skin);
  AddFlat(a, c, d, out, skin);
}

Vector3 Masonry::At(int corner) const {
  return {positions_[3 * corner], positions_[3 * corner + 1],
          positions_[3 * corner + 2]};
}

void Masonry::Move(Vector3 by) {
  for (std::size_t k = 0; k + 2 < positions_.size(); k += 3) {
    positions_[k] += by.x;
    positions_[k + 1] += by.y;
    positions_[k + 2] += by.z;
  }
}

Vector3 Masonry::NormalAt(int corner) const {
  return {normals_[3 * corner], normals_[3 * corner + 1],
          normals_[3 * corner + 2]};
}

Masonry::Corner Masonry::CornerAt(int corner) const {
  const auto k = static_cast<std::size_t>(corner);
  return {At(corner),
          NormalAt(corner),
          {uvs_[2 * k], uvs_[2 * k + 1]},
          {colors_[4 * k], colors_[4 * k + 1], colors_[4 * k + 2], 255}};
}

Stuff Masonry::StuffAt(int corner) const {
  return static_cast<Stuff>(colors_[4 * static_cast<std::size_t>(corner) + 3] /
                            8);
}

void Masonry::Append(const Masonry& other) {
  const auto append = [](auto& own, const auto& more) {
    own.insert(own.end(), more.begin(), more.end());
  };
  append(positions_, other.positions_);
  append(normals_, other.normals_);
  append(uvs_, other.uvs_);
  append(light_, other.light_);
  append(colors_, other.colors_);
}

void Masonry::Fit() {
  positions_.shrink_to_fit();
  normals_.shrink_to_fit();
  uvs_.shrink_to_fit();
  light_.shrink_to_fit();
  colors_.shrink_to_fit();
}

Vector2 Masonry::LightOf(int corner) const {
  return {light_[2 * corner], light_[2 * corner + 1]};
}

void Masonry::Light(int corner, float sky, float torches) {
  light_[2 * corner] = sky;
  light_[2 * corner + 1] = torches;
}

void Masonry::Warm(int corner, float torches) {
  const auto k = static_cast<std::size_t>(corner);
  const Stuff stuff = StuffAt(corner);
  if (stuff != Stuff::kGlass && stuff != Stuff::kPane &&
      stuff != Stuff::kStained && stuff != Stuff::kStainedPane &&
      stuff != Stuff::kFlame) {
    light_[2 * k + 1] = std::min(light_[2 * k + 1] + torches, 1.4f);
  }
}

void Masonry::Shine(int from, float glow) {
  for (int corner = from; corner < corners(); ++corner) {
    Light(corner, 1.0f, glow);
  }
}

Mesh Masonry::Upload() const {
  Mesh mesh{};
  mesh.vertexCount = corners();
  mesh.triangleCount = triangles();
  mesh.vertices = MeshArray(positions_);
  mesh.normals = MeshArray(normals_);
  mesh.texcoords = MeshArray(uvs_);
  mesh.texcoords2 = MeshArray(light_);
  mesh.colors = MeshArray(colors_);
  UploadMesh(&mesh, false);
  return mesh;
}

WallFrame WallFrame::Flat(Vector3 origin, Vector3 along, Vector3 out) {
  WallFrame frame;
  frame.origin_ = {origin.x, 0.0f, origin.z};
  frame.along_ = along;
  frame.out_ = out;
  return frame;
}

WallFrame WallFrame::Round(Vector3 middle, float radius, bool inward) {
  WallFrame frame;
  frame.origin_ = {middle.x, 0.0f, middle.z};
  frame.radius_ = radius;
  frame.way_ = inward ? -1.0f : 1.0f;
  return frame;
}

Vector3 WallFrame::Out(float u) const {
  if (!round()) {
    return out_;
  }
  const float angle = u / radius_;
  return {way_ * std::cos(angle), 0.0f, way_ * std::sin(angle)};
}

Vector3 WallFrame::Along(float u) const {
  if (!round()) {
    return along_;
  }
  const float angle = u / radius_;
  return {-std::sin(angle), 0.0f, std::cos(angle)};
}

Vector3 WallFrame::At(float u, float v, float out) const {
  if (!round()) {
    return {origin_.x + u * along_.x + out * out_.x, v,
            origin_.z + u * along_.z + out * out_.z};
  }
  const float angle = u / radius_;
  const float from = radius_ + way_ * out;
  return {origin_.x + from * std::cos(angle), v,
          origin_.z + from * std::sin(angle)};
}

float Gap::Low(float u) const {
  if (!round) {
    return sill;
  }
  const float x = std::clamp((u - middle) / half, -1.0f, 1.0f);
  return (sill + top) / 2.0f - half * std::sqrt(1.0f - x * x);
}

float Gap::High(float u) const {
  const float x = std::min(std::abs(u - middle), half);
  if (round) {
    const float share = x / half;
    return (sill + top) / 2.0f + half * std::sqrt(1.0f - share * share);
  }
  const float rise = top - spring;
  if (rise <= 0.0f) {
    return top;
  }
  if (rise < half) {
    const float share = x / half;
    return spring + rise * std::sqrt(1.0f - share * share);
  }
  // Two arcs that meet in a point.
  const float radius = (rise * rise + half * half) / (2.0f * half);
  const float from = radius - half + x;
  return spring + std::sqrt(std::max(radius * radius - from * from, 0.0f));
}

float Gap::Reach(float v) const {
  if (v < sill || v > top) {
    return 0.0f;
  }
  if (round) {
    const float up = v - (sill + top) / 2.0f;
    return std::sqrt(std::max(half * half - up * up, 0.0f));
  }
  const float rise = top - spring;
  if (v <= spring || rise <= 0.0f) {
    return half;
  }
  if (rise < half) {
    const float share = (v - spring) / rise;
    return half * std::sqrt(std::max(1.0f - share * share, 0.0f));
  }
  const float radius = (rise * rise + half * half) / (2.0f * half);
  const float up = v - spring;
  return std::sqrt(std::max(radius * radius - up * up, 0.0f)) - radius + half;
}

std::vector<float> Gap::Stops() const {
  if (!round && top <= spring) {
    return {middle - half, middle + half};
  }
  const int stops = round ? 2 * kArchStops : kArchStops;
  std::vector<float> at;
  for (int k = -stops; k <= stops; ++k) {
    // Closer together where the curve is steep.
    const float share = static_cast<float>(k) / static_cast<float>(stops);
    at.push_back(middle + half * std::sin(share * PI / 2.0f));
  }
  return at;
}

std::vector<Vector2> Gap::Outline() const {
  std::vector<Vector2> outline;
  const std::vector<float> stops = Stops();
  if (!round) {
    outline.push_back({middle - half, sill});
  }
  for (const float u : stops) {
    outline.push_back({u, High(u)});
  }
  if (round) {
    for (std::size_t k = stops.size() - 1; k-- > 1;) {
      outline.push_back({stops[k], Low(stops[k])});
    }
  } else {
    outline.push_back({middle + half, sill});
  }
  return outline;
}

Gap Gap::Inside(float by) const {
  Gap inner = *this;
  const bool flat = spring >= top;
  inner.half -= by;
  inner.sill += by;
  inner.top -= by;
  if (flat || inner.top < inner.spring) {
    inner.spring = inner.top;
  }
  return inner;
}

void AddFace(Masonry& masonry, const WallFrame& frame, const FaceShape& shape,
             const Skin& skin) {
  const auto crest = [&shape](float u) {
    if (shape.crest.empty()) {
      return shape.v1;
    }
    for (std::size_t k = 1; k < shape.crest.size(); ++k) {
      const Vector2 a = shape.crest[k - 1];
      const Vector2 b = shape.crest[k];
      if (u <= b.x || k + 1 == shape.crest.size()) {
        const float share =
            b.x > a.x ? std::clamp((u - a.x) / (b.x - a.x), 0.0f, 1.0f) : 0.0f;
        return std::lerp(a.y, b.y, share);
      }
    }
    return shape.v1;
  };
  std::vector<float> us;
  const int across = std::max(
      1, static_cast<int>(std::ceil((shape.u1 - shape.u0) / shape.step_u)));
  for (int k = 0; k <= across; ++k) {
    us.push_back(std::lerp(shape.u0, shape.u1,
                           static_cast<float>(k) / static_cast<float>(across)));
  }
  for (const Gap& gap : shape.gaps) {
    for (const float u : gap.Stops()) {
      if (u > shape.u0 && u < shape.u1) {
        us.push_back(u);
      }
    }
  }
  for (const Vector2& point : shape.crest) {
    if (point.x > shape.u0 && point.x < shape.u1) {
      us.push_back(point.x);
    }
  }
  Settle(us);
  struct Span {
    float low[2];
    float high[2];
  };
  const std::size_t columns = us.size() - 1;
  std::vector<std::vector<Span>> spans(columns);
  std::vector<std::vector<float>> breaks(us.size());
  for (std::size_t k = 0; k < columns; ++k) {
    const float middle = (us[k] + us[k + 1]) / 2.0f;
    std::vector<const Gap*> in;
    for (const Gap& gap : shape.gaps) {
      if (std::abs(middle - gap.middle) < gap.half) {
        in.push_back(&gap);
      }
    }
    std::ranges::sort(in, {}, &Gap::sill);
    Span span{{shape.v0, shape.v0}, {}};
    const auto within = [&](std::size_t column, float v) {
      return std::clamp(v, shape.v0, std::max(crest(us[column]), shape.v0));
    };
    for (const Gap* gap : in) {
      span.high[0] = within(k, gap->Low(us[k]));
      span.high[1] = within(k + 1, gap->Low(us[k + 1]));
      spans[k].push_back(span);
      span.low[0] = within(k, gap->High(us[k]));
      span.low[1] = within(k + 1, gap->High(us[k + 1]));
    }
    span.high[0] = crest(us[k]);
    span.high[1] = crest(us[k + 1]);
    spans[k].push_back(span);
    for (const Span& each : spans[k]) {
      for (const std::size_t side : {0, 1}) {
        breaks[k + side].push_back(each.low[side]);
        breaks[k + side].push_back(each.high[side]);
      }
    }
  }
  const float tallest = shape.crest.empty()
                            ? shape.v1
                            : std::ranges::max(shape.crest, {}, &Vector2::y).y;
  const bool shaded = skin.foot < 1.0f || skin.head < 1.0f;
  for (std::size_t k = 0; k < us.size(); ++k) {
    float v = shape.v0 + shape.step_v;
    while (v < tallest) {
      breaks[k].push_back(v);
      v += shape.step_v;
    }
    if (shaded) {
      breaks[k].push_back(shape.v0 + 0.7f);
      breaks[k].push_back(crest(us[k]) - 0.7f);
    }
    Settle(breaks[k]);
  }
  const auto corner = [&](std::size_t k, float v) {
    const float u = us[k];
    float shade = 1.0f;
    if (v <= shape.v0 + kApart) {
      shade = skin.foot;
    } else if (v >= crest(u) - kApart) {
      shade = skin.head;
    }
    return Masonry::Corner{frame.At(u, v, 0.0f), frame.Out(u),
                           Vector2Add({u, v}, skin.shift),
                           shade < 1.0f ? Shade(skin.tint, shade) : skin.tint};
  };
  const auto chain = [&](std::size_t k, float low, float high) {
    std::vector<float> links{low};
    for (const float v : breaks[k]) {
      if (v > low + kApart && v < high - kApart) {
        links.push_back(v);
      }
    }
    if (high > low + kApart) {
      links.push_back(high);
    }
    return links;
  };
  for (std::size_t k = 0; k < columns; ++k) {
    for (const Span& span : spans[k]) {
      if (span.high[0] <= span.low[0] + kApart &&
          span.high[1] <= span.low[1] + kApart) {
        continue;
      }
      const std::vector<float> left = chain(k, span.low[0], span.high[0]);
      const std::vector<float> right = chain(k + 1, span.low[1], span.high[1]);
      std::size_t i = 0;
      std::size_t j = 0;
      while (i + 1 < left.size() || j + 1 < right.size()) {
        const bool up_left =
            j + 1 >= right.size() ||
            (i + 1 < left.size() && left[i + 1] <= right[j + 1]);
        if (up_left) {
          masonry.Add(corner(k, left[i]), corner(k + 1, right[j]),
                      corner(k, left[i + 1]), skin.stuff);
          ++i;
        } else {
          masonry.Add(corner(k, left[i]), corner(k + 1, right[j]),
                      corner(k + 1, right[j + 1]), skin.stuff);
          ++j;
        }
      }
    }
  }
}

std::vector<Vector2> Runs(float u0, float u1, float v,
                          std::span<const Gap> gaps) {
  std::vector<Gap> in;
  for (const Gap& gap : gaps) {
    if (v > gap.sill - 0.05f && v < gap.top + 0.05f) {
      in.push_back(gap);
    }
  }
  std::ranges::sort(in, {}, &Gap::middle);
  std::vector<Vector2> runs;
  float from = u0;
  for (const Gap& gap : in) {
    if (gap.middle - gap.half > from + 0.1f) {
      runs.push_back({from, std::min(gap.middle - gap.half, u1)});
    }
    from = std::max(from, gap.middle + gap.half);
  }
  if (u1 > from + 0.1f) {
    runs.push_back({from, u1});
  }
  return runs;
}

void AddPane(Masonry& masonry, const WallFrame& frame, const Gap& gap,
             float out, const Skin& skin) {
  const std::vector<float> stops = gap.Stops();
  const auto corner = [&](float u, float v) {
    return Masonry::Corner{
        frame.At(u, v, out), frame.Out(u),
        Vector2Add({u - gap.middle, v - gap.sill}, skin.shift), skin.tint};
  };
  for (std::size_t k = 0; k + 1 < stops.size(); ++k) {
    const float a = stops[k];
    const float b = stops[k + 1];
    masonry.Add(corner(a, gap.Low(a)), corner(b, gap.Low(b)),
                corner(b, gap.High(b)), corner(a, gap.High(a)), skin.stuff);
  }
}

void AddReveal(Masonry& masonry, const WallFrame& frame, const Gap& outer,
               const Gap& inner, float from, float to, const Skin& skin) {
  std::vector<Vector2> edge = outer.Outline();
  std::vector<Vector2> back = inner.Outline();
  // Along the sill as well.
  edge.push_back(edge.front());
  back.push_back(back.front());
  const Vector2 middle{outer.middle, (outer.sill + outer.top) / 2.0f};
  const Vector3 inside = frame.At(middle.x, middle.y, (from + to) / 2.0f);
  float along = 0.0f;
  for (std::size_t k = 0; k + 1 < edge.size(); ++k) {
    const Vector3 a = frame.At(edge[k].x, edge[k].y, from);
    const Vector3 b = frame.At(edge[k + 1].x, edge[k + 1].y, from);
    const Vector3 c = frame.At(back[k + 1].x, back[k + 1].y, to);
    const Vector3 d = frame.At(back[k].x, back[k].y, to);
    const float length = Vector3Distance(a, b);
    if (length < kApart) {
      continue;
    }
    Vector3 normal = Vector3Normalize(
        Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a)));
    if (Vector3DotProduct(normal, Vector3Subtract(inside, a)) < 0.0f) {
      normal = Vector3Negate(normal);
    }
    const float deep = std::abs(to - from);
    const auto corner = [&](Vector3 at, float u, float v, float shade) {
      return Masonry::Corner{at, normal, Vector2Add({u, v}, skin.shift),
                             Shade(skin.tint, shade)};
    };
    masonry.Add(corner(a, 0.0f, along, 1.0f),
                corner(b, 0.0f, along + length, 1.0f),
                corner(c, deep, along + length, skin.head),
                corner(d, deep, along, skin.head), skin.stuff);
    along += length;
  }
}

void AddMould(Masonry& masonry, const WallFrame& frame,
              std::span<const Vector2> line, bool closed,
              std::span<const Vector2> profile, const Skin& skin) {
  const std::size_t count = line.size();
  if (count < 2 || profile.size() < 2) {
    return;
  }
  const auto left = [&](std::size_t k) {
    const auto way = [&](std::size_t from, std::size_t to) {
      return Vector2Normalize(Vector2Subtract(line[to], line[from]));
    };
    const bool first = k == 0 && !closed;
    const bool last = k + 1 == count && !closed;
    const Vector2 in = first ? way(0, 1) : way((k + count - 1) % count, k);
    const Vector2 on = last ? in : way(k, (k + 1) % count);
    const Vector2 mean = Vector2Normalize(Vector2Add(in, on));
    // Longer round a corner, for the profile to keep the width.
    const float turn = std::max(Vector2DotProduct(mean, on), 0.4f);
    return Vector2{-mean.y / turn, mean.x / turn};
  };
  const auto place = [&](std::size_t k, const Vector2& across,
                         const Vector2& point) {
    const Vector2 at = Vector2Add(line[k], Vector2Scale(across, point.x));
    return frame.At(at.x, at.y, point.y);
  };
  const std::size_t spans = closed ? count : count - 1;
  float along = 0.0f;
  for (std::size_t k = 0; k < spans; ++k) {
    const std::size_t next = (k + 1) % count;
    const Vector2 here = left(k);
    const Vector2 there = left(next);
    const float length = Vector2Distance(line[k], line[next]);
    // Inside the profile, for the faces to look away from it.
    Vector2 heart{};
    for (const Vector2& point : profile) {
      heart = Vector2Add(heart, point);
    }
    heart = Vector2Scale(heart, 1.0f / static_cast<float>(profile.size()));
    const Vector3 core =
        Vector3Lerp(place(k, here, heart), place(next, there, heart), 0.5f);
    float round = 0.0f;
    for (std::size_t p = 0; p + 1 < profile.size(); ++p) {
      const Vector3 a = place(k, here, profile[p]);
      const Vector3 b = place(next, there, profile[p]);
      const Vector3 c = place(next, there, profile[p + 1]);
      const Vector3 d = place(k, here, profile[p + 1]);
      Vector3 normal = Vector3Normalize(
          Vector3CrossProduct(Vector3Subtract(c, a), Vector3Subtract(d, b)));
      const Vector3 middle = Vector3Lerp(a, c, 0.5f);
      if (Vector3DotProduct(normal, Vector3Subtract(middle, core)) < 0.0f) {
        normal = Vector3Negate(normal);
      }
      const float wide = Vector2Distance(profile[p], profile[p + 1]);
      const auto corner = [&](Vector3 at, float u, float v) {
        return Masonry::Corner{at, normal, Vector2Add({u, v}, skin.shift),
                               skin.tint};
      };
      masonry.Add(corner(a, along, round), corner(b, along + length, round),
                  corner(c, along + length, round + wide),
                  corner(d, along, round + wide), skin.stuff);
      round += wide;
    }
    along += length;
  }
  if (closed) {
    return;
  }
  for (const bool end : {false, true}) {
    const std::size_t k = end ? count - 1 : 0;
    const Vector2 across = left(k);
    const Vector2 way = end ? Vector2Subtract(line[k], line[k - 1])
                            : Vector2Subtract(line[0], line[1]);
    const Vector3 along_face = frame.Along(line[k].x);
    const Vector3 out =
        Vector3Add(Vector3Scale(along_face, way.x), {0.0f, way.y, 0.0f});
    for (std::size_t p = 1; p + 1 < profile.size(); ++p) {
      masonry.AddFlat(place(k, across, profile[0]),
                      place(k, across, profile[p]),
                      place(k, across, profile[p + 1]), out, skin);
    }
  }
}

void AddBox(Masonry& masonry, Vector3 middle, Vector3 half, float yaw,
            const Skin& skin) {
  const Vector3 right{std::cos(yaw), 0.0f, -std::sin(yaw)};
  const Vector3 ahead{std::sin(yaw), 0.0f, std::cos(yaw)};
  const auto at = [&](float x, float y, float z) {
    return Vector3{middle.x + x * half.x * right.x + z * half.z * ahead.x,
                   middle.y + y * half.y,
                   middle.z + x * half.x * right.z + z * half.z * ahead.z};
  };
  const Vector3 up{0.0f, 1.0f, 0.0f};
  masonry.AddFlat(at(-1, 1, -1), at(1, 1, -1), at(1, 1, 1), at(-1, 1, 1), up,
                  skin);
  masonry.AddFlat(at(-1, -1, -1), at(1, -1, -1), at(1, -1, 1), at(-1, -1, 1),
                  Vector3Negate(up), skin);
  for (const float side : {-1.0f, 1.0f}) {
    masonry.AddFlat(at(side, -1, -1), at(side, 1, -1), at(side, 1, 1),
                    at(side, -1, 1), Vector3Scale(right, side), skin);
    masonry.AddFlat(at(-1, -1, side), at(-1, 1, side), at(1, 1, side),
                    at(1, -1, side), Vector3Scale(ahead, side), skin);
  }
}

void AddBeam(Masonry& masonry, Vector3 from, Vector3 to, float half_across,
             float half_up, const Skin& skin) {
  const Vector3 way = Vector3Normalize(Vector3Subtract(to, from));
  const Vector3 up = std::abs(way.y) > 0.99f ? Vector3{1.0f, 0.0f, 0.0f}
                                             : Vector3{0.0f, 1.0f, 0.0f};
  const Vector3 across = Vector3Normalize(Vector3CrossProduct(way, up));
  const Vector3 over = Vector3CrossProduct(across, way);
  const auto at = [&](Vector3 end, float x, float y) {
    return Vector3Add(end, Vector3Add(Vector3Scale(across, x * half_across),
                                      Vector3Scale(over, y * half_up)));
  };
  const float length = Vector3Distance(from, to);
  // The grain goes along the beam.
  const auto side = [&](float ax, float ay, float bx, float by, Vector3 out) {
    const float wide = std::hypot((ax - bx) * half_across, (ay - by) * half_up);
    const auto corner = [&](Vector3 at_, float u, float v) {
      return Masonry::Corner{at_, out, Vector2Add({u, v}, skin.shift),
                             skin.tint};
    };
    masonry.Add(corner(at(from, ax, ay), 0.0f, 0.0f),
                corner(at(from, bx, by), 0.0f, wide),
                corner(at(to, bx, by), length, wide),
                corner(at(to, ax, ay), length, 0.0f), skin.stuff);
  };
  side(-1, 1, 1, 1, over);
  side(-1, -1, 1, -1, Vector3Negate(over));
  side(1, -1, 1, 1, across);
  side(-1, -1, -1, 1, Vector3Negate(across));
  masonry.AddFlat(at(from, -1, -1), at(from, 1, -1), at(from, 1, 1),
                  at(from, -1, 1), Vector3Negate(way), skin);
  masonry.AddFlat(at(to, -1, -1), at(to, 1, -1), at(to, 1, 1), at(to, -1, 1),
                  way, skin);
}

void AddLathe(Masonry& masonry, Vector3 axis, std::span<const Vector2> profile,
              int sides, bool smooth, const Skin& skin, float from,
              float sweep) {
  float up = 0.0f;
  for (std::size_t p = 0; p + 1 < profile.size(); ++p) {
    const Vector2 a = profile[p];
    const Vector2 b = profile[p + 1];
    const float length = Vector2Distance(a, b);
    // Out of the profile's left when it goes up.
    const Vector2 out = Vector2Normalize({b.y - a.y, -(b.x - a.x)});
    const float round = std::max({a.x, b.x, 0.05f});
    for (int k = 0; k < sides; ++k) {
      const auto turn = [&](int step) {
        return 2.0f * PI *
               (from +
                sweep * static_cast<float>(step) / static_cast<float>(sides));
      };
      const float here = turn(k);
      const float there = turn(k + 1);
      const auto corner = [&](const Vector2& point, float angle, float v) {
        const float facing = smooth ? angle : (here + there) / 2.0f;
        return Masonry::Corner{
            {axis.x + point.x * std::cos(angle), axis.y + point.y,
             axis.z + point.x * std::sin(angle)},
            {out.x * std::cos(facing), out.y, out.x * std::sin(facing)},
            Vector2Add({angle * round, v}, skin.shift),
            skin.tint};
      };
      masonry.Add(corner(a, here, up), corner(a, there, up),
                  corner(b, there, up + length), corner(b, here, up + length),
                  skin.stuff);
    }
    up += length;
  }
}

Color Dressed::Tone(uint32_t seed, int i) const {
  const float hue = Dice(seed, i, 61);
  const Color own = hue < 0.22f   ? ColorLerp(stone, warm, 0.8f)
                    : hue > 0.82f ? ColorLerp(stone, cool, 0.7f)
                                  : stone;
  return Shade(own, 0.84f + 0.27f * Dice(seed, i, 62));
}

void AddShaft(Masonry& masonry, Vector3 axis, std::span<const Vector2> profile,
              const Dressed& stones, uint32_t seed) {
  // In meters.
  constexpr float kDeep = 0.05f;
  constexpr float kBevel = 0.045f;
  constexpr float kHalfJoint = 0.012f;
  constexpr float kSpan = 0.45f;
  const float low = profile.front().y;
  const float high = profile.back().y;
  const auto radius = [&](float y) {
    for (std::size_t k = 0; k + 1 < profile.size(); ++k) {
      const Vector2& from = profile[k];
      const Vector2& to = profile[k + 1];
      if (y <= to.y) {
        return std::lerp(from.x, to.x,
                         std::max(y - from.y, 0.0f) / (to.y - from.y));
      }
    }
    return profile.back().x;
  };
  const float widest = std::ranges::max(profile, {}, &Vector2::x).x;
  std::vector<Vector2> core(profile.begin(), profile.end());
  for (Vector2& point : core) {
    point.x -= kDeep;
  }
  AddLathe(masonry, axis, core,
           std::max(8, static_cast<int>(2.0f * PI * widest / kSpan)), true,
           {.stuff = Stuff::kStone, .tint = stones.mortar});

  const int courses =
      std::max(1, static_cast<int>(std::round((high - low) / stones.tall)));
  const int around = std::max(
      3, static_cast<int>(std::round(2.0f * PI * widest / stones.wide)));
  const auto level = [&](int course) {
    const bool end = course == 0 || course == courses;
    const float off = end ? 0.0f : 0.3f * (Dice(seed, course, 51) - 0.5f);
    return std::lerp(
        low, high,
        (static_cast<float>(course) + off) / static_cast<float>(courses));
  };
  const auto seam = [&](int course, int k) {
    const float off = 0.24f * (Dice(seed, 97 * course + k % around, 52) - 0.5f);
    return 2.0f * PI *
           (static_cast<float>(k) + off +
            0.5f * static_cast<float>(course % 2)) /
           static_cast<float>(around);
  };
  struct Line {
    float at;
    float out;
  };
  for (int course = 0; course < courses; ++course) {
    const float from = level(course) + kHalfJoint;
    const float to = level(course + 1) - kHalfJoint;
    const std::array<Line, 4> rows = {{{from, -kDeep},
                                       {from + kBevel, 0.0f},
                                       {to - kBevel, 0.0f},
                                       {to, -kDeep}}};
    for (int k = 0; k < around; ++k) {
      const int i = 64 * course + k;
      const float joint = kHalfJoint / widest;
      const float bevel = kBevel / widest;
      const float left = seam(course, k) + joint;
      const float right = seam(course, k + 1) - joint;
      const int spans = std::max(
          2, static_cast<int>(std::ceil((right - left) * widest / kSpan)));
      std::vector<Line> columns{{left, -kDeep}};
      for (int span = 0; span <= spans; ++span) {
        columns.push_back(
            {std::lerp(left + bevel, right - bevel,
                       static_cast<float>(span) / static_cast<float>(spans)),
             0.0f});
      }
      columns.push_back({right, -kDeep});
      const float proud = 0.024f * (Dice(seed, i, 53) - 0.5f);
      const Color tone = stones.Tone(seed, i);
      const auto at = [&](const Line& column, const Line& row) {
        const float r = radius(row.at) + std::min(column.out, row.out) + proud;
        return Vector3{axis.x + r * std::cos(column.at), axis.y + row.at,
                       axis.z + r * std::sin(column.at)};
      };
      for (std::size_t r = 0; r + 1 < rows.size(); ++r) {
        for (std::size_t c = 0; c + 1 < columns.size(); ++c) {
          const Vector3 a = at(columns[c], rows[r]);
          const Vector3 b = at(columns[c + 1], rows[r]);
          const Vector3 up = at(columns[c + 1], rows[r + 1]);
          const Vector3 d = at(columns[c], rows[r + 1]);
          const float middle = (columns[c].at + columns[c + 1].at) / 2.0f;
          const bool face = r == 1 && c > 0 && c + 2 < columns.size();
          if (!face) {
            masonry.AddFlat(a, b, up, d,
                            {std::cos(middle), 0.0f, std::sin(middle)},
                            {.stuff = Stuff::kStone, .tint = tone});
            continue;
          }
          const auto corner = [&](Vector3 place, float angle) {
            return Masonry::Corner{place,
                                   {std::cos(angle), 0.0f, std::sin(angle)},
                                   {angle * widest, place.y - axis.y},
                                   tone};
          };
          masonry.Add(corner(a, columns[c].at), corner(b, columns[c + 1].at),
                      corner(up, columns[c + 1].at), corner(d, columns[c].at),
                      Stuff::kStone);
        }
      }
    }
  }
}

void AddLoft(Masonry& masonry, std::span<const Ring> rings, int sides,
             const Skin& skin) {
  const std::size_t count = rings.size();
  if (count < 2) {
    return;
  }
  const auto corner = [&](std::size_t k, int side) {
    const Vector3 before = rings[k > 0 ? k - 1 : 0].middle;
    const Vector3 after = rings[std::min(k + 1, count - 1)].middle;
    const Vector3 way = Vector3Normalize(Vector3Subtract(after, before));
    const Vector3 up = std::abs(way.y) > 0.95f ? Vector3{0.0f, 0.0f, 1.0f}
                                               : Vector3{0.0f, 1.0f, 0.0f};
    const Vector3 across = Vector3Normalize(Vector3CrossProduct(way, up));
    const Vector3 over = Vector3CrossProduct(across, way);
    const float angle =
        2.0f * PI * static_cast<float>(side) / static_cast<float>(sides);
    return Vector3Add(
        rings[k].middle,
        Vector3Add(Vector3Scale(across, rings[k].half_across * std::cos(angle)),
                   Vector3Scale(over, rings[k].half_up * std::sin(angle))));
  };
  for (std::size_t k = 0; k + 1 < count; ++k) {
    const Vector3 core =
        Vector3Lerp(rings[k].middle, rings[k + 1].middle, 0.5f);
    for (int side = 0; side < sides; ++side) {
      const Vector3 a = corner(k, side);
      const Vector3 b = corner(k, (side + 1) % sides);
      const Vector3 c = corner(k + 1, (side + 1) % sides);
      const Vector3 d = corner(k + 1, side);
      const Vector3 out = Vector3Subtract(Vector3Lerp(a, c, 0.5f), core);
      masonry.AddFlat(a, b, c, out, skin);
      masonry.AddFlat(a, c, d, out, skin);
    }
  }
  for (const bool end : {false, true}) {
    const std::size_t k = end ? count - 1 : 0;
    const Vector3 out =
        Vector3Subtract(rings[k].middle, rings[end ? count - 2 : 1].middle);
    for (int side = 0; side < sides; ++side) {
      masonry.AddFlat(rings[k].middle, corner(k, side),
                      corner(k, (side + 1) % sides), out, skin);
    }
  }
}

}  // namespace nanommo
