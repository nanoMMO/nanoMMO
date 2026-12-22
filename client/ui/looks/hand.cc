#include "client/ui/looks/hand.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/woodcut.h"

namespace nanommo::looks {

namespace {

constexpr float kTau = 2.0f * std::numbers::pi_v<float>;

ImVec2 Plus(ImVec2 a, ImVec2 b) { return {a.x + b.x, a.y + b.y}; }
ImVec2 Minus(ImVec2 a, ImVec2 b) { return {a.x - b.x, a.y - b.y}; }
ImVec2 Times(ImVec2 a, float by) { return {a.x * by, a.y * by}; }
float Size(ImVec2 a) { return std::hypot(a.x, a.y); }

ImVec2 Unit(ImVec2 a) {
  const float size = Size(a);
  return size > 1e-5f ? Times(a, 1.0f / size) : ImVec2{0.0f, 0.0f};
}

// Out of a clockwise shape, with y down.
ImVec2 Out(ImVec2 along) { return {along.y, -along.x}; }

float Area(const Path& path) {
  float area = 0.0f;
  for (std::size_t i = 0; i < path.size(); ++i) {
    const ImVec2 a = path[i];
    const ImVec2 b = path[(i + 1) % path.size()];
    area += a.x * b.y - b.x * a.y;
  }
  return area / 2.0f;
}

// Each side in turn, with points between its corners at uneven places.
template <typename Off>
Path Along(const Path& path, uint32_t seed, float step, Off off) {
  Path out;
  float gone = 0.0f;
  for (std::size_t i = 0; i < path.size(); ++i) {
    const ImVec2 a = path[i];
    const ImVec2 b = path[(i + 1) % path.size()];
    const float length = Size(Minus(b, a));
    const ImVec2 along = Unit(Minus(b, a));
    const ImVec2 normal = Out(along);
    out.push_back(a);
    const uint32_t side = seed * 31u + static_cast<uint32_t>(i) * 977u;
    float at = step * (0.4f + 0.8f * Chance(side));
    for (uint32_t k = 1; at < length - 0.35f * step; ++k) {
      const float by = off(gone + at, side + k * 13u);
      out.push_back(Plus(Plus(a, Times(along, at)), Times(normal, by)));
      at += step * (0.45f + 1.1f * Chance(side + k * 7u));
    }
    gone += length;
  }
  return out;
}

struct Reader {
  const char* at;

  float Number() {
    char* end = nullptr;
    const float number = std::strtof(at, &end);
    at = end;
    return number;
  }
  ImVec2 Point() {
    const float x = Number();
    return {x, Number()};
  }
  void Skip() {
    while (*at == ' ' || *at == ',') {
      ++at;
    }
  }
  bool Digit() {
    Skip();
    return *at == '-' || *at == '.' || (*at >= '0' && *at <= '9');
  }
};

}  // namespace

float Chance(uint32_t seed) {
  uint32_t x = seed * 0x9E3779B9u + 0x7F4A7C15u;
  x ^= x >> 16;
  x *= 0x85EBCA6Bu;
  x ^= x >> 13;
  x *= 0xC2B2AE35u;
  x ^= x >> 16;
  return static_cast<float>(x >> 8) / 16777216.0f;
}

float Drift(float at, uint32_t seed) {
  const float floor = std::floor(at);
  const float share = at - floor;
  const auto step = static_cast<uint32_t>(static_cast<int>(floor) + 100000);
  const float a = Chance(seed * 131u + step);
  const float b = Chance(seed * 131u + step + 1u);
  const float ease = share * share * (3.0f - 2.0f * share);
  return 2.0f * (a + (b - a) * ease) - 1.0f;
}

ImU32 Mixed(ImU32 from, ImU32 to, float share) {
  const float s = std::clamp(share, 0.0f, 1.0f);
  ImU32 out = 0;
  for (int shift = 0; shift < 32; shift += 8) {
    const float a = static_cast<float>((from >> shift) & 0xFF);
    const float b = static_cast<float>((to >> shift) & 0xFF);
    out |= static_cast<ImU32>(std::lround(a + (b - a) * s)) << shift;
  }
  return out;
}

Path Between(ImVec2 from, ImVec2 to, int points) {
  Path path;
  for (int i = 0; i < points; ++i) {
    path.push_back(Plus(
        from, Times(Minus(to, from),
                    static_cast<float>(i) / static_cast<float>(points - 1))));
  }
  return path;
}

Path Rect(ImVec2 min, ImVec2 max) {
  return {min, {max.x, min.y}, max, {min.x, max.y}};
}

Path Round(ImVec2 centre, float radius, int sides) {
  Path path;
  for (int i = 0; i < sides; ++i) {
    const float a = kTau * static_cast<float>(i) / static_cast<float>(sides);
    path.push_back(
        {centre.x + radius * std::sin(a), centre.y - radius * std::cos(a)});
  }
  return path;
}

Path Moved(Path path, ImVec2 by) {
  for (ImVec2& point : path) {
    point = Plus(point, by);
  }
  return path;
}

Path Turned(Path path, ImVec2 about, float radians) {
  const float c = std::cos(radians);
  const float s = std::sin(radians);
  for (ImVec2& point : path) {
    const ImVec2 d = Minus(point, about);
    point = {about.x + d.x * c - d.y * s, about.y + d.x * s + d.y * c};
  }
  return path;
}

Path Grown(const Path& path, float by) {
  Path out;
  const std::size_t n = path.size();
  for (std::size_t i = 0; i < n; ++i) {
    const ImVec2 before = Unit(Minus(path[i], path[(i + n - 1) % n]));
    const ImVec2 after = Unit(Minus(path[(i + 1) % n], path[i]));
    const ImVec2 normal = Unit(Plus(Out(before), Out(after)));
    const float lean =
        std::max(normal.x * Out(after).x + normal.y * Out(after).y, 0.45f);
    out.push_back(Plus(path[i], Times(normal, by / lean)));
  }
  return out;
}

Path Clockwise(Path path) {
  if (Area(path) < 0.0f) {
    std::ranges::reverse(path);
  }
  return path;
}

Path Drawn(const char* path, int bends) {
  Path out;
  Reader in{path};
  char command = 'M';
  for (;;) {
    in.Skip();
    if (*in.at == '\0' || *in.at == 'Z') {
      break;
    }
    if (!in.Digit()) {
      command = *in.at++;
    }
    if (command == 'M' || command == 'L') {
      out.push_back(in.Point());
      continue;
    }
    const ImVec2 a = out.back();
    ImVec2 b = in.Point();
    ImVec2 c = in.Point();
    ImVec2 d = c;
    if (command == 'C') {
      d = in.Point();
    } else {
      c = {b.x + (d.x - b.x) / 3.0f, b.y + (d.y - b.y) / 3.0f};
      b = {a.x + (b.x - a.x) * 2.0f / 3.0f, a.y + (b.y - a.y) * 2.0f / 3.0f};
    }
    for (int i = 1; i <= bends; ++i) {
      const float t = static_cast<float>(i) / static_cast<float>(bends);
      const float u = 1.0f - t;
      const float w0 = u * u * u;
      const float w1 = 3.0f * u * u * t;
      const float w2 = 3.0f * u * t * t;
      const float w3 = t * t * t;
      out.push_back({w0 * a.x + w1 * b.x + w2 * c.x + w3 * d.x,
                     w0 * a.y + w1 * b.y + w2 * c.y + w3 * d.y});
    }
  }
  return out;
}

Path Knifed(const Path& path, uint32_t seed, float step, float depth) {
  return Along(path, seed, step, [depth](float, uint32_t k) {
    return depth * (2.0f * Chance(k) - 1.0f);
  });
}

Path Sheared(const Path& path, uint32_t seed, float step, float depth) {
  return Along(path, seed, step * 0.25f, [=](float at, uint32_t) {
    return depth * Drift(at / step, seed);
  });
}

Path Chipped(const Path& path, uint32_t seed, float step, float depth) {
  return Along(path, seed, step, [depth](float, uint32_t k) {
    const float bite = Chance(k);
    return -depth * (bite > 0.72f ? 1.0f : 0.28f * bite);
  });
}

void Fill(ImDrawList* draw, const Path& path, ImU32 color) {
  if (path.size() >= 3) {
    draw->AddConcavePolyFilled(path.data(), static_cast<int>(path.size()),
                               color);
  }
}

Width Even(float width) {
  return [width](float) { return width / 2.0f; };
}

Width Swelling(float width) {
  return [width](float share) {
    return width / 2.0f *
           std::pow(std::max(std::sin(share * std::numbers::pi_v<float>), 0.0f),
                    0.55f);
  };
}

Width Tapering(float width) {
  return [width](float share) {
    const float in = std::min(share / 0.08f, 1.0f);
    return width / 2.0f * in * (1.0f - std::pow(share, 1.6f));
  };
}

float Length(const Path& path, bool closed) {
  float length = 0.0f;
  for (std::size_t i = 0; i + 1 < path.size(); ++i) {
    length += Size(Minus(path[i + 1], path[i]));
  }
  if (closed && path.size() > 1) {
    length += Size(Minus(path.front(), path.back()));
  }
  return length;
}

Path Resampled(const Path& path, bool closed, float step) {
  Path source = path;
  if (closed && !path.empty()) {
    source.push_back(path.front());
  }
  const float length = Length(source, false);
  const int count = std::max(2, static_cast<int>(std::lround(length / step)));
  Path out;
  std::size_t side = 0;
  float passed = 0.0f;
  for (int i = 0; i < count + (closed ? 0 : 1); ++i) {
    const float at = length * static_cast<float>(i) / static_cast<float>(count);
    float here = Size(Minus(source[side + 1], source[side]));
    while (side + 2 < source.size() && passed + here < at) {
      passed += here;
      ++side;
      here = Size(Minus(source[side + 1], source[side]));
    }
    const float share = here > 0.0f ? (at - passed) / here : 0.0f;
    out.push_back(
        Plus(source[side], Times(Minus(source[side + 1], source[side]),
                                 std::clamp(share, 0.0f, 1.0f))));
  }
  return out;
}

void Stroke(ImDrawList* draw, const Path& path, const Width& width, ImU32 color,
            bool closed) {
  const int n = static_cast<int>(path.size());
  if (n < 2) {
    return;
  }
  const float length = std::max(Length(path, closed), 1e-3f);
  const int rows = closed ? n + 1 : n;
  const ImVec2 white = ImGui::GetDrawListSharedData() != nullptr
                           ? ImGui::GetFontTexUvWhitePixel()
                           : ImVec2{0.0f, 0.0f};
  const ImU32 clear = color & ~IM_COL32_A_MASK;
  constexpr float kFringe = 1.0f;
  draw->PrimReserve((rows - 1) * 18, rows * 4);
  const unsigned int first = draw->_VtxCurrentIdx;
  float gone = 0.0f;
  for (int row = 0; row < rows; ++row) {
    const int i = row % n;
    const bool start = !closed && i == 0;
    const bool end = !closed && i == n - 1;
    const auto at = [&](int k) {
      return path[static_cast<std::size_t>((k + n) % n)];
    };
    const ImVec2 before = start ? ImVec2{} : Unit(Minus(at(i), at(i - 1)));
    const ImVec2 after = end ? ImVec2{} : Unit(Minus(at(i + 1), at(i)));
    const ImVec2 normal = Unit(Out(Plus(before, after)));
    if (row > 0) {
      gone += Size(Minus(at(i), at(row - 1)));
    }
    const float half = width(std::min(gone / length, 1.0f));
    // A line under a pixel wide keeps its width and loses its strength.
    const float shown = std::min(2.0f * half, 1.0f);
    const float inner = std::max(half - 0.5f * kFringe, 0.0f);
    const float outer = inner + kFringe;
    const ImU32 ink =
        clear | (static_cast<ImU32>(
                     shown * static_cast<float>(color >> IM_COL32_A_SHIFT))
                 << IM_COL32_A_SHIFT);
    const ImVec2 p = at(i);
    draw->PrimWriteVtx(Plus(p, Times(normal, outer)), white, clear);
    draw->PrimWriteVtx(Plus(p, Times(normal, inner)), white, ink);
    draw->PrimWriteVtx(Plus(p, Times(normal, -inner)), white, ink);
    draw->PrimWriteVtx(Plus(p, Times(normal, -outer)), white, clear);
  }
  for (int row = 0; row + 1 < rows; ++row) {
    const unsigned int a = first + static_cast<unsigned int>(row) * 4;
    for (unsigned int k = 0; k < 3; ++k) {
      for (const unsigned int v :
           {a + k, a + k + 1, a + k + 5, a + k, a + k + 5, a + k + 4}) {
        draw->PrimWriteIdx(static_cast<ImDrawIdx>(v));
      }
    }
  }
}

void Hatch(ImDrawList* draw, const Path& path, float radians, float gap,
           float reach, float width, uint32_t seed, ImU32 color) {
  const ImVec2 way{std::cos(radians), std::sin(radians)};
  const ImVec2 across{-way.y, way.x};
  float low = FLT_MAX;
  float high = -FLT_MAX;
  for (const ImVec2 point : path) {
    const float at = point.x * across.x + point.y * across.y;
    low = std::min(low, at);
    high = std::max(high, at);
  }
  std::vector<float> crossings;
  uint32_t row = 0;
  for (float at = low + gap * 0.7f; at < high; ++row) {
    crossings.clear();
    for (std::size_t i = 0; i < path.size(); ++i) {
      const ImVec2 a = path[i];
      const ImVec2 b = path[(i + 1) % path.size()];
      const float from = a.x * across.x + a.y * across.y - at;
      const float to = b.x * across.x + b.y * across.y - at;
      if ((from < 0.0f) != (to < 0.0f)) {
        const float share = from / (from - to);
        crossings.push_back((a.x + (b.x - a.x) * share) * way.x +
                            (a.y + (b.y - a.y) * share) * way.y);
      }
    }
    std::ranges::sort(crossings);
    for (std::size_t k = 0; k + 1 < crossings.size(); k += 2) {
      const uint32_t cut = seed * 71u + row * 5u + static_cast<uint32_t>(k);
      const float room = crossings[k + 1] - crossings[k];
      const float length =
          std::min(reach * (0.55f + 0.7f * Chance(cut)), room * 0.8f);
      if (length > gap * 0.6f) {
        const float from = crossings[k] - 0.5f;
        const float to = from + length;
        const float bend = at + gap * 0.12f * (2.0f * Chance(cut + 1u) - 1.0f);
        const float half = from + 0.6f * length;
        const float turn = (at + bend) / 2.0f;
        Stroke(
            draw,
            {{from * way.x + at * across.x, from * way.y + at * across.y},
             {half * way.x + turn * across.x, half * way.y + turn * across.y},
             {to * way.x + bend * across.x, to * way.y + bend * across.y}},
            [width](float share) {
              return width / 2.0f * (1.0f - share * share);
            },
            color);
      }
    }
    at += gap * (0.8f + 0.4f * Chance(seed * 17u + row));
  }
}

int Stitches(ImDrawList* draw, const Path& path, bool closed, float length,
             float gap, float width, uint32_t seed, ImU32 color, float share,
             ImU32 holes) {
  const float whole = Length(path, closed);
  const int count =
      std::max(1, static_cast<int>(std::lround(whole / (length + gap))));
  const Path points =
      Resampled(path, closed, whole / static_cast<float>(count * 2));
  const auto at = [&](int k) {
    return points[static_cast<std::size_t>(k) % points.size()];
  };
  const int sewn =
      static_cast<int>(std::lround(share * static_cast<float>(count)));
  for (int i = 0; i < count; ++i) {
    const ImVec2 middle{(at(2 * i).x + at(2 * i + 1).x) / 2.0f,
                        (at(2 * i).y + at(2 * i + 1).y) / 2.0f};
    const ImVec2 along = Unit(Minus(at(2 * i + 1), at(2 * i)));
    const uint32_t k = seed * 57u + static_cast<uint32_t>(i);
    const float lean = 0.16f * (2.0f * Chance(k) - 1.0f);
    const ImVec2 way{along.x - along.y * lean, along.y + along.x * lean};
    const float half = length * (0.44f + 0.14f * Chance(k + 9000u));
    const ImVec2 off =
        Times(Out(along), width * 0.35f * (2.0f * Chance(k + 5000u) - 1.0f));
    const ImVec2 a = Plus(Plus(middle, off), Times(way, -half));
    const ImVec2 b = Plus(Plus(middle, off), Times(way, half));
    if (i < sewn) {
      Stroke(
          draw, Between(a, b, 5),
          [width](float s) {
            return width / 2.0f * (s < 0.02f || s > 0.98f ? 0.45f : 1.0f);
          },
          color);
    } else if (holes != 0) {
      draw->AddCircleFilled(a, width * 0.42f, holes, 8);
      draw->AddCircleFilled(b, width * 0.42f, holes, 8);
    }
  }
  return count;
}

ImVec2 Extent(ImFont* font, float size, const std::string& text) {
  return font->CalcTextSizeA(std::round(size), FLT_MAX, 0.0f, text.c_str());
}

void Write(ImDrawList* draw, ImFont* font, float size, ImVec2 at, ImU32 color,
           const std::string& text) {
  draw->AddText(font, std::round(size), {std::floor(at.x), std::floor(at.y)},
                color, text.c_str());
}

void WriteCut(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
              ImU32 color, ImU32 block, float reach, const std::string& text) {
  // A heading over the world stands on its own block.
  if (Dark() && font != GetFonts().title) {
    if (GroundNow() == Ground::kInk) {
      WriteOver(draw, font, size, at, InkFor(color, Ground::kInk), text);
    } else {
      Write(draw, font, size, at, color, text);
    }
    return;
  }
  const int around = reach > 4.0f ? 14 : 8;
  const int rings = reach > 6.0f ? 2 : 1;
  for (int ring = 1; ring <= rings; ++ring) {
    for (int i = 0; i < around; ++i) {
      const float a = kTau * static_cast<float>(i) / static_cast<float>(around);
      const float r =
          reach * static_cast<float>(ring) / static_cast<float>(rings) *
          (0.86f + 0.28f * Chance(static_cast<uint32_t>(i * 7 + ring)));
      draw->AddText(font, std::round(size),
                    {std::floor(at.x) + r * std::cos(a),
                     std::floor(at.y) + r * std::sin(a)},
                    block, text.c_str());
    }
  }
  Write(draw, font, size, at, color, text);
}

}  // namespace nanommo::looks
