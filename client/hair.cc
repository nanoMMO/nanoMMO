#include "client/hair.h"

#include <meshoptimizer.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#if !defined(__EMSCRIPTEN__)
#include <thread>
#endif

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// The grid the hair's surface is found on, in head units, and how many of
// its cells a coarse cell spans, whose corners say where to look closer.
constexpr float kCell = 0.03f;
constexpr int kCoarse = 4;
constexpr Vector3 kLow = {-1.8f, -2.6f, -1.8f};
constexpr Vector3 kHigh = {1.8f, 1.6f, 1.7f};

float Saturate(float x) { return std::clamp(x, 0.0f, 1.0f); }

float Smooth(float from, float to, float x) {
  const float t = Saturate((x - from) / (to - from));
  return t * t * (3.0f - 2.0f * t);
}

uint32_t Mixed(uint32_t x) {
  x ^= x >> 16U;
  x *= 0x7feb352dU;
  x ^= x >> 15U;
  x *= 0x846ca68bU;
  x ^= x >> 16U;
  return x;
}

// A number in [0, 1) that a point and a seed pick, the same each time.
float Hashed(Vector3 p, uint32_t seed) {
  auto quantized = [](float v) {
    return static_cast<uint32_t>(
        static_cast<int32_t>(std::lround(v * 4096.0f)));
  };
  const uint32_t h = Mixed(
      quantized(p.x) ^ Mixed(quantized(p.y) ^ Mixed(quantized(p.z) ^ seed)));
  return static_cast<float>(h & 0xFFFFFFU) / static_cast<float>(0x1000000U);
}

// Signed distances, negative inside.
float Ellipsoid(Vector3 p, Vector3 radii) {
  const float k0 = Vector3Length(Vector3Divide(p, radii));
  const float k1 =
      Vector3Length(Vector3Divide(p, Vector3Multiply(radii, radii)));
  return k1 > 0.0f ? k0 * (k0 - 1.0f) / k1
                   : -std::min({radii.x, radii.y, radii.z});
}

// Unions and intersections that round the seam over about k.
float SmoothMin(float a, float b, float k) {
  const float h = std::max(k - std::fabs(a - b), 0.0f) / k;
  return std::min(a, b) - h * h * k * 0.25f;
}
float SmoothMax(float a, float b, float k) { return -SmoothMin(-a, -b, k); }

using Field = std::function<float(Vector3)>;

Vector3 Gradient(const Field& f, Vector3 p) {
  constexpr float kStep = 0.005f;
  return Vector3Normalize(
      {f({p.x + kStep, p.y, p.z}) - f({p.x - kStep, p.y, p.z}),
       f({p.x, p.y + kStep, p.z}) - f({p.x, p.y - kStep, p.z}),
       f({p.x, p.y, p.z + kStep}) - f({p.x, p.y, p.z - kStep})});
}

// Where a line out from the head's middle leaves the field's inside.
Vector3 Project(const Field& f, Vector3 way) {
  float inside = 0.02f;
  float outside = inside;
  while (outside < 4.0f && f(Vector3Scale(way, outside)) < 0.0f) {
    inside = outside;
    outside += 0.02f;
  }
  for (int i = 0; i < 24; ++i) {
    const float middle = 0.5f * (inside + outside);
    (f(Vector3Scale(way, middle)) < 0.0f ? inside : outside) = middle;
  }
  return Vector3Scale(way, 0.5f * (inside + outside));
}

// Between four heights round the head, from the front, at 0, to the back,
// at 1, by how far round a point is.
float Round(float round, float front, float temple, float side, float back) {
  if (round < 0.25f) {
    return Lerp(front, temple, Smooth(0.08f, 0.25f, round));
  }
  if (round < 0.5f) {
    return Lerp(temple, side, Smooth(0.25f, 0.5f, round));
  }
  return Lerp(side, back, Smooth(0.5f, 0.9f, round));
}

float RoundOf(Vector3 p) { return std::fabs(std::atan2(p.x, p.z)) / kPi; }

// Runs fn for each of 0 to n - 1, over the machine's cores where it has
// threads, as a browser's build doesn't. Each n is one thread's alone.
void Spread(int n, const std::function<void(int)>& fn) {
#if defined(__EMSCRIPTEN__)
  for (int i = 0; i < n; ++i) {
    fn(i);
  }
#else
  const int workers =
      static_cast<int>(std::clamp(std::thread::hardware_concurrency(), 1U, 8U));
  std::vector<std::thread> threads;
  for (int w = 0; w < workers; ++w) {
    threads.emplace_back([&, w] {
      for (int i = w; i < n; i += workers) {
        fn(i);
      }
    });
  }
  for (std::thread& thread : threads) {
    thread.join();
  }
#endif
}

// A lock of hair, a path with, at each point, which way is across it and
// which way is out, and how wide and thick it is there, in a box.
struct Lock {
  std::vector<Vector3> path;
  std::vector<Vector3> side;
  std::vector<Vector3> out;
  std::vector<float> width;
  std::vector<float> thickness;
  Vector3 low{};
  Vector3 high{};
};

// The distance to a piece of a lock, from its point i to the next, a tube
// flattened across its way out from the head.
float PieceDistance(const Lock& lock, size_t i, Vector3 p) {
  {
    const Vector3 a = lock.path[i];
    const Vector3 ba = Vector3Subtract(lock.path[i + 1], a);
    const float h = Saturate(Vector3DotProduct(Vector3Subtract(p, a), ba) /
                             Vector3DotProduct(ba, ba));
    const Vector3 d = Vector3Subtract(p, Vector3Add(a, Vector3Scale(ba, h)));
    const float w = Lerp(lock.width[i], lock.width[i + 1], h);
    const float t = Lerp(lock.thickness[i], lock.thickness[i + 1], h);
    const Vector3 side = Vector3Lerp(lock.side[i], lock.side[i + 1], h);
    const Vector3 out = Vector3Lerp(lock.out[i], lock.out[i + 1], h);
    const float r = std::min(w, t);
    const float e = Vector3Length(
        {Vector3DotProduct(d, side) / w, Vector3DotProduct(d, out) / t,
         Vector3DotProduct(d, Vector3Normalize(ba)) / r});
    return (e - 1.0f) * r;
  }
}

float LockDistance(const Lock& lock, Vector3 p) {
  float best = 1e9f;
  for (size_t i = 0; i + 1 < lock.path.size(); ++i) {
    best = std::min(best, PieceDistance(lock, i, p));
  }
  return best;
}

// The locks' pieces filed by where they are, in boxes of the coarse grid's
// size, so a point looks only at the pieces near it.
class Pieces {
 public:
  static constexpr float kBox = kCell * kCoarse;

  explicit Pieces(const std::vector<Lock>& locks) : locks_(locks) {
    for (int a = 0; a < 3; ++a) {
      size_[a] =
          static_cast<int>(std::ceil((At(kHigh, a) - At(kLow, a)) / kBox)) + 1;
    }
    boxes_.resize(static_cast<size_t>(size_[0]) * size_[1] * size_[2]);
    for (size_t l = 0; l < locks.size(); ++l) {
      const Lock& lock = locks[l];
      for (size_t i = 0; i + 1 < lock.path.size(); ++i) {
        // Far enough round it that past it, the smooth join doesn't reach.
        const float pad = std::max({lock.width[i], lock.thickness[i],
                                    lock.width[i + 1], lock.thickness[i + 1]}) +
                          0.1f;
        const Vector3 low = Vector3Subtract(
            Vector3Min(lock.path[i], lock.path[i + 1]), {pad, pad, pad});
        const Vector3 high = Vector3Add(
            Vector3Max(lock.path[i], lock.path[i + 1]), {pad, pad, pad});
        const auto [i0, j0, k0] = BoxOf(low);
        const auto [i1, j1, k1] = BoxOf(high);
        for (int k = k0; k <= k1; ++k) {
          for (int j = j0; j <= j1; ++j) {
            for (int b = i0; b <= i1; ++b) {
              boxes_[Index(b, j, k)].push_back(
                  {static_cast<int>(l), static_cast<int>(i)});
            }
          }
        }
      }
    }
  }

  // The nearest lock to the point, by its place in the list, how far it is,
  // and how far the next nearest is; -1 for none near.
  struct Near {
    int lock = -1;
    float first = 1e9f;
    float second = 1e9f;
  };

  // Each lock near the point, run smoothly into the distance by about k.
  float Join(float d, Vector3 p, float k, Near* near = nullptr) const {
    const auto [i, j, kk] = BoxOf(p);
    int lock = -1;
    float best = 1e9f;
    auto done = [&] {
      if (lock < 0) {
        return;
      }
      d = SmoothMin(d, best, k);
      if (near != nullptr) {
        if (best < near->first) {
          near->second = near->first;
          near->first = best;
          near->lock = lock;
        } else if (best < near->second) {
          near->second = best;
        }
      }
    };
    for (const auto& [l, piece] : boxes_[Index(i, j, kk)]) {
      if (l != lock) {
        done();
        lock = l;
        best = 1e9f;
      }
      best = std::min(best, PieceDistance(locks_[l], piece, p));
    }
    done();
    return d;
  }

 private:
  static float At(Vector3 v, int a) {
    return a == 0 ? v.x : a == 1 ? v.y : v.z;
  }

  std::array<int, 3> BoxOf(Vector3 p) const {
    std::array<int, 3> box{};
    for (int a = 0; a < 3; ++a) {
      box[a] = std::clamp(
          static_cast<int>(std::floor((At(p, a) - At(kLow, a)) / kBox)), 0,
          size_[a] - 1);
    }
    return box;
  }

  size_t Index(int i, int j, int k) const {
    return (static_cast<size_t>(k) * size_[1] + j) * size_[0] + i;
  }

  const std::vector<Lock>& locks_;
  std::array<int, 3> size_{};
  std::vector<std::vector<std::pair<int, int>>> boxes_;
};

bool InBox(const Lock& lock, Vector3 p) {
  return p.x >= lock.low.x && p.y >= lock.low.y && p.z >= lock.low.z &&
         p.x <= lock.high.x && p.y <= lock.high.y && p.z <= lock.high.z;
}

// A lock along the path, its width and thickness at the root, narrowing to
// the tip by the taper.
Lock Shaped(std::vector<Vector3> path, float width, float thickness,
            float taper) {
  std::vector<float> at(path.size(), 0.0f);
  for (size_t i = 1; i < path.size(); ++i) {
    at[i] = at[i - 1] + Vector3Distance(path[i], path[i - 1]);
  }
  Lock lock;
  lock.low = lock.high = path[0];
  for (size_t i = 0; i < path.size(); ++i) {
    const float t = at[i] / at.back();
    const Vector3 along = Vector3Normalize(Vector3Subtract(
        path[std::min(i + 1, path.size() - 1)], path[i > 0 ? i - 1 : 0]));
    // Out from the line down the middle of the head and the back.
    const Vector3 axis = {0.0f, std::clamp(path[i].y, -2.5f, 0.0f), -0.1f};
    Vector3 out = Vector3Subtract(path[i], axis);
    out = Vector3Subtract(out,
                          Vector3Scale(along, Vector3DotProduct(out, along)));
    out = Vector3Length(out) < 1e-3f ? Vector3{0.0f, 0.0f, 1.0f}
                                     : Vector3Normalize(out);
    lock.out.push_back(out);
    lock.side.push_back(Vector3CrossProduct(along, out));
    lock.width.push_back(
        std::max(0.008f, width * std::pow(1.0f - t, taper) *
                             (1.0f + 0.25f * std::sin(kPi * t))));
    lock.thickness.push_back(
        std::max(0.012f, thickness * Lerp(0.25f, 1.0f, Smooth(0.0f, 0.3f, t)) *
                             std::sqrt(1.0f - t)));
    lock.low = Vector3Min(lock.low, path[i]);
    lock.high = Vector3Max(lock.high, path[i]);
  }
  const float pad = width * 1.3f + 0.12f;
  lock.low = Vector3Subtract(lock.low, {pad, pad, pad});
  lock.high = Vector3Add(lock.high, {pad, pad, pad});
  lock.path = std::move(path);
  return lock;
}

// Locks from roots spread evenly over the head, above the hairline, along
// paths that flow away from the crown and fall, kept out of the solid.
std::vector<Lock> Locks(const figures::Locks& style, const Field& scalp,
                        const Field& solid) {
  constexpr Vector3 kCrown = {0.0f, 1.2f, -0.15f};
  constexpr float kStep = 0.06f;
  std::vector<Lock> locks;
  const float golden = kPi * (3.0f - std::sqrt(5.0f));
  const int roots = static_cast<int>(style.roots());
  for (int r = 0; r < roots; ++r) {
    const float y = 1.0f - 2.0f * (static_cast<float>(r) + 0.5f) /
                               static_cast<float>(roots);
    const float across = std::sqrt(1.0f - y * y);
    const float turn = golden * static_cast<float>(r);
    const Vector3 root =
        Project(scalp, {std::cos(turn) * across, y, std::sin(turn) * across});
    const float round = RoundOf(root);
    if (root.y < Round(round, style.line_front(), style.line_temple(),
                       style.line_side(), style.line_back()) +
                     0.15f) {
      continue;
    }
    const float end = Round(round, style.end_front(), style.end_temple(),
                            style.end_side(), style.end_back());
    const Vector3 normal = Gradient(scalp, root);
    Vector3 away = Vector3Subtract(root, kCrown);
    away = Vector3Subtract(
        away, Vector3Scale(normal, Vector3DotProduct(away, normal)));
    if (Vector3Length(away) < 1e-3f) {
      away = {0.0f, 0.0f, 1.0f};
    }
    Vector3 heading = Vector3Normalize(
        Vector3Add(Vector3Normalize(away), Vector3Scale(normal, style.lift())));
    std::vector<Vector3> path = {
        Vector3Subtract(root, Vector3Scale(normal, 0.06f))};
    Vector3 p = root;
    float length = 0.0f;
    const float clearance = style.thickness() * 0.8f;
    for (int i = 0; i < 120; ++i) {
      // Out from the middle as it falls, which gives the hair its volume.
      Vector3 outward = {p.x, 0.0f, p.z + 0.1f};
      outward = Vector3Length(outward) > 1e-3f ? Vector3Normalize(outward)
                                               : Vector3Zero();
      heading = Vector3Normalize(Vector3Add(
          Vector3Add(heading, {0.0f, -style.gravity(), 0.0f}),
          Vector3Scale(outward, style.flare() * Smooth(0.0f, -1.0f, p.y))));
      Vector3 next = Vector3Add(p, Vector3Scale(heading, kStep));
      // Out of the solid, and lying on the head while it faces up or
      // across; where it turns to face down, the lock falls.
      for (int push = 0; push < 3; ++push) {
        const float d = solid(next);
        if (d < clearance) {
          next = Vector3Subtract(
              next, Vector3Scale(Gradient(solid, next), d - clearance));
          continue;
        }
        const float over = scalp(next);
        const Vector3 g = Gradient(scalp, next);
        if (g.y <= style.hug() || over > clearance + 0.3f || over < clearance) {
          break;
        }
        next = Vector3Subtract(next, Vector3Scale(g, over - clearance));
      }
      heading = Vector3Normalize(Vector3Subtract(next, p));
      length += Vector3Distance(next, p);
      p = next;
      path.push_back(p);
      if (p.y < end && length > style.min_length()) {
        break;
      }
    }
    if (path.size() < 4) {
      continue;
    }
    const float width = style.width() * Lerp(0.8f, 1.2f, Hashed(root, 7));
    locks.push_back(
        Shaped(std::move(path), width, style.thickness(), style.taper()));
  }
  return locks;
}

// A tail tied at the back of the head, which hangs down its back.
Lock Tail(const figures::Locks& style) {
  std::vector<Vector3> path;
  const float top = 0.25f;
  const int steps = 12;
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    const float fall = t * style.tail();
    path.push_back(
        {0.0f, top - fall,
         -1.05f - style.volume() - 0.25f * std::sin(t * kPi * 0.6f)});
  }
  Lock lock = Shaped(std::move(path), 0.16f, 0.16f, 0.0f);
  // Round, gathered at the tie and full below it, to a soft point.
  for (size_t i = 0; i < lock.width.size(); ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(steps);
    const float r = 0.25f * Lerp(0.7f, 1.0f, Smooth(0.0f, 0.3f, t)) *
                    (1.0f - 0.55f * Smooth(0.45f, 1.0f, t));
    lock.width[i] = r;
    lock.thickness[i] = r;
  }
  return lock;
}

// The surface where the field is 0, by surface nets on the grid, with a corner
// in each cell it crosses, at the middle of where it crosses the cell's edges,
// moved onto it, and a quad over each edge it crosses. The field is looked at
// closely near its surface, which the coarse grid's corners show.
struct Surface {
  std::vector<Vector3> points;
  std::vector<unsigned int> indices;
};

Surface Nets(const Field& f) {
  const int nx =
      static_cast<int>(std::ceil((kHigh.x - kLow.x) / kCell / kCoarse)) *
          kCoarse +
      1;
  const int ny =
      static_cast<int>(std::ceil((kHigh.y - kLow.y) / kCell / kCoarse)) *
          kCoarse +
      1;
  const int nz =
      static_cast<int>(std::ceil((kHigh.z - kLow.z) / kCell / kCoarse)) *
          kCoarse +
      1;
  auto index = [&](int i, int j, int k) {
    return (static_cast<size_t>(k) * ny + j) * nx + i;
  };
  auto place = [&](int i, int j, int k) {
    return Vector3{kLow.x + i * kCell, kLow.y + j * kCell, kLow.z + k * kCell};
  };
  std::vector<float> value(static_cast<size_t>(nx) * ny * nz, 0.0f);
  const int cx = (nx - 1) / kCoarse;
  const int cy = (ny - 1) / kCoarse;
  const int cz = (nz - 1) / kCoarse;
  auto coarse = [&](int i, int j, int k) {
    return value[index(i * kCoarse, j * kCoarse, k * kCoarse)];
  };
  Spread(cz + 1, [&](int k) {
    for (int j = 0; j <= cy; ++j) {
      for (int i = 0; i <= cx; ++i) {
        value[index(i * kCoarse, j * kCoarse, k * kCoarse)] =
            f(place(i * kCoarse, j * kCoarse, k * kCoarse));
      }
    }
  });
  // Near the surface, each point on its own, and far from it, as the coarse
  // cell's corners have it. The field changes by no more than the distance
  // moved, so a coarse cell whose corners are all further from the surface
  // than its middle is from them has none of the surface in it.
  const float near = kCell * kCoarse * 0.9f;
  std::vector<unsigned char> close(static_cast<size_t>(cx) * cy * cz, 0);
  auto cell = [&](int i, int j, int k) {
    return (static_cast<size_t>(k) * cy + j) * cx + i;
  };
  for (int k = 0; k < cz; ++k) {
    for (int j = 0; j < cy; ++j) {
      for (int i = 0; i < cx; ++i) {
        for (int c = 0; c < 8; ++c) {
          if (std::fabs(coarse(i + (c & 1), j + ((c >> 1) & 1),
                               k + ((c >> 2) & 1))) < near) {
            close[cell(i, j, k)] = 1;
          }
        }
      }
    }
  }
  Spread(nz, [&](int k) {
    const int k0 = std::min(k / kCoarse, cz - 1);
    const int k1 = k % kCoarse == 0 ? std::max(k / kCoarse - 1, 0) : k0;
    for (int j = 0; j < ny; ++j) {
      const int j0 = std::min(j / kCoarse, cy - 1);
      const int j1 = j % kCoarse == 0 ? std::max(j / kCoarse - 1, 0) : j0;
      for (int i = 0; i < nx; ++i) {
        if (i % kCoarse == 0 && j % kCoarse == 0 && k % kCoarse == 0) {
          continue;
        }
        const int i0 = std::min(i / kCoarse, cx - 1);
        const int i1 = i % kCoarse == 0 ? std::max(i / kCoarse - 1, 0) : i0;
        // On a coarse cell's face, edge or corner, it's in each cell there.
        bool exact = false;
        for (int c = 0; c < 8 && !exact; ++c) {
          exact = close[cell((c & 1) != 0 ? i1 : i0, (c & 2) != 0 ? j1 : j0,
                             (c & 4) != 0 ? k1 : k0)] != 0;
        }
        if (exact) {
          value[index(i, j, k)] = f(place(i, j, k));
          continue;
        }
        const float x = static_cast<float>(i - i0 * kCoarse) / kCoarse;
        const float y = static_cast<float>(j - j0 * kCoarse) / kCoarse;
        const float z = static_cast<float>(k - k0 * kCoarse) / kCoarse;
        value[index(i, j, k)] = Lerp(
            Lerp(Lerp(coarse(i0, j0, k0), coarse(i0 + 1, j0, k0), x),
                 Lerp(coarse(i0, j0 + 1, k0), coarse(i0 + 1, j0 + 1, k0), x),
                 y),
            Lerp(Lerp(coarse(i0, j0, k0 + 1), coarse(i0 + 1, j0, k0 + 1), x),
                 Lerp(coarse(i0, j0 + 1, k0 + 1),
                      coarse(i0 + 1, j0 + 1, k0 + 1), x),
                 y),
            z);
      }
    }
  });
  Surface s;
  std::vector<int> corner(value.size(), -1);
  constexpr int kEdges[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7},
                                 {0, 2}, {1, 3}, {4, 6}, {5, 7},
                                 {0, 4}, {1, 5}, {2, 6}, {3, 7}};
  for (int k = 0; k + 1 < nz; ++k) {
    for (int j = 0; j + 1 < ny; ++j) {
      for (int i = 0; i + 1 < nx; ++i) {
        float v[8];
        Vector3 c[8];
        int inside = 0;
        for (int b = 0; b < 8; ++b) {
          const int di = b & 1;
          const int dj = (b >> 1) & 1;
          const int dk = (b >> 2) & 1;
          v[b] = value[index(i + di, j + dj, k + dk)];
          c[b] = place(i + di, j + dj, k + dk);
          inside += v[b] < 0.0f ? 1 : 0;
        }
        if (inside == 0 || inside == 8) {
          continue;
        }
        Vector3 sum = Vector3Zero();
        int count = 0;
        for (const auto& e : kEdges) {
          if ((v[e[0]] < 0.0f) == (v[e[1]] < 0.0f)) {
            continue;
          }
          sum = Vector3Add(sum, Vector3Lerp(c[e[0]], c[e[1]],
                                            v[e[0]] / (v[e[0]] - v[e[1]])));
          ++count;
        }
        corner[index(i, j, k)] = static_cast<int>(s.points.size());
        s.points.push_back(Vector3Scale(sum, 1.0f / static_cast<float>(count)));
      }
    }
  }
  // Onto the surface, by no more than part of a cell at a time, which keeps
  // thin tips from folding over.
  Spread(static_cast<int>(s.points.size()), [&](int i) {
    Vector3& p = s.points[i];
    for (int step = 0; step < 2; ++step) {
      const float d = std::clamp(f(p), -0.4f * kCell, 0.4f * kCell);
      p = Vector3Subtract(p, Vector3Scale(Gradient(f, p), d));
    }
  });
  auto quad = [&](size_t a, size_t b, size_t c, size_t d, bool flip) {
    const int q[4] = {corner[a], corner[b], corner[c], corner[d]};
    if (q[0] < 0 || q[1] < 0 || q[2] < 0 || q[3] < 0) {
      return;
    }
    // Split one way or the other, as the corners pick.
    const int o = (Mixed(static_cast<uint32_t>(q[0]) * 7919U +
                         static_cast<uint32_t>(q[2])) &
                   1U) != 0U
                      ? 1
                      : 0;
    const auto at = [&](int n) {
      return static_cast<unsigned int>(q[(n + o) % 4]);
    };
    if (flip) {
      s.indices.insert(s.indices.end(),
                       {at(0), at(2), at(1), at(0), at(3), at(2)});
    } else {
      s.indices.insert(s.indices.end(),
                       {at(0), at(1), at(2), at(0), at(2), at(3)});
    }
  };
  for (int k = 1; k + 1 < nz; ++k) {
    for (int j = 1; j + 1 < ny; ++j) {
      for (int i = 1; i + 1 < nx; ++i) {
        const bool in = value[index(i, j, k)] < 0.0f;
        if (in != (value[index(i + 1, j, k)] < 0.0f)) {
          quad(index(i, j - 1, k - 1), index(i, j, k - 1), index(i, j, k),
               index(i, j - 1, k), !in);
        }
        if (in != (value[index(i, j + 1, k)] < 0.0f)) {
          quad(index(i - 1, j, k - 1), index(i - 1, j, k), index(i, j, k),
               index(i, j, k - 1), !in);
        }
        if (in != (value[index(i, j, k + 1)] < 0.0f)) {
          quad(index(i - 1, j - 1, k), index(i, j - 1, k), index(i, j, k),
               index(i - 1, j, k), !in);
        }
      }
    }
  }
  return s;
}

}  // namespace

Grown Grow(const figures::Locks& style, const Field& body) {
  const float volume = style.volume();
  // The head, a ball of radius 1, and the hair's inside over it, a little
  // fuller on top.
  auto head = [](Vector3 p) { return Vector3Length(p) - 1.0f; };
  auto scalp = [&](Vector3 p) {
    return head(p) - volume - 0.05f * Smooth(0.3f, 1.0f, p.y);
  };
  // Where the locks can't go, the head, the body, and a mask over the face
  // from the brows down.
  auto solid = [&](Vector3 p) {
    return std::min({scalp(p) + 0.02f, body(p),
                     Ellipsoid(Vector3Subtract(p, {0.0f, -0.35f, 0.75f}),
                               {0.75f, 0.62f, 0.55f})});
  };
  const std::vector<Lock> locks =
      style.bald() ? std::vector<Lock>{} : Locks(style, scalp, solid);
  const Pieces pieces(locks);
  const bool tail = style.tail() > 0.0f;
  const Lock tied = tail ? Tail(style) : Lock{};
  const float thickness = style.thickness();
  auto hair = [&](Vector3 p) {
    float d = 1e9f;
    if (!style.bald()) {
      const float line =
          Round(RoundOf(p), style.line_front(), style.line_temple(),
                style.line_side(), style.line_back());
      d = pieces.Join(SmoothMax(scalp(p) - thickness * 0.7f, line - p.y, 0.05f),
                      p, 0.06f);
    }
    if (tail && InBox(tied, p)) {
      d = SmoothMin(d, LockDistance(tied, p), 0.1f);
      d = std::min(d, Ellipsoid(Vector3Subtract(p, tied.path[1]),
                                {0.17f, 0.17f, 0.14f}));
    }
    if (style.beard() > 0.0f) {
      // Over the head below the cheeks and in front of the ears, and down
      // over the chin.
      const float shell = head(p) - style.beard();
      const float frontal = p.z / std::max(Vector3Length(p), 1e-3f);
      const float below =
          p.y - Lerp(-0.1f, -0.62f, Smooth(0.15f, 0.75f, frontal));
      const float front = -0.15f - p.z;
      float beard = SmoothMax(shell, SmoothMax(below, front, 0.1f), 0.08f);
      beard = SmoothMin(beard,
                        Ellipsoid(Vector3Subtract(p, {0.0f, -0.82f, 0.48f}),
                                  {0.38f, 0.32f, 0.3f}),
                        0.12f);
      d = std::min(d, beard);
    }
    return d;
  };
  const Surface surface = Nets(hair);
  std::vector<unsigned int> fewer = surface.indices;
  const size_t wanted =
      static_cast<size_t>(style.triangles() > 0 ? style.triangles() : 1200U) *
      3U;
  if (wanted < fewer.size()) {
    float error = 0.0f;
    fewer.resize(meshopt_simplify(fewer.data(), surface.indices.data(),
                                  surface.indices.size(), &surface.points[0].x,
                                  surface.points.size(), sizeof(Vector3),
                                  wanted, 0.05f, 0, &error));
  }
  // The corners the triangles left use, in their own list.
  Grown grown;
  std::vector<int> kept(surface.points.size(), -1);
  for (unsigned int& corner : fewer) {
    if (kept[corner] < 0) {
      kept[corner] = static_cast<int>(grown.points.size());
      grown.points.push_back(surface.points[corner]);
    }
    corner = static_cast<unsigned int>(kept[corner]);
  }
  // Each corner moved in or out a little, so neighbouring facets catch the
  // light differently, as a low-poly model made by hand does.
  grown.normals.resize(grown.points.size());
  Spread(static_cast<int>(grown.points.size()), [&](int i) {
    Vector3& p = grown.points[i];
    grown.normals[i] = Gradient(hair, p);
    p = Vector3Add(
        p, Vector3Scale(grown.normals[i], (Hashed(p, 21) - 0.5f) * 0.02f));
  });
  const int count = static_cast<int>(fewer.size() / 3);
  grown.triangles.resize(count);
  grown.shades.resize(count);
  Spread(count, [&](int i) {
    std::array<int, 3> t = {static_cast<int>(fewer[3 * i]),
                            static_cast<int>(fewer[3 * i + 1]),
                            static_cast<int>(fewer[3 * i + 2])};
    const Vector3 a = grown.points[t[0]];
    const Vector3 b = grown.points[t[1]];
    const Vector3 c = grown.points[t[2]];
    const Vector3 middle =
        Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.0f / 3.0f);
    // Facing out, where folding at a thin tip turned it in.
    if (Vector3DotProduct(
            Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)),
            Gradient(hair, middle)) < 0.0f) {
      std::swap(t[1], t[2]);
    }
    grown.triangles[i] = t;
    // Darker in among the hair, near the head, each lock a shade of its own,
    // and darker still along the seams where two locks meet.
    const float deep = Smooth(0.0f, 0.18f, scalp(middle));
    Pieces::Near near;
    pieces.Join(0.0f, middle, 0.06f, &near);
    float shade = 1.0f;
    if (near.lock >= 0 && near.first < 0.06f) {
      shade = Lerp(0.84f, 1.0f,
                   Hashed({static_cast<float>(near.lock), 0.0f, 0.0f}, 13));
      shade *= Lerp(0.75f, 1.0f, Smooth(0.0f, 0.04f, near.second - near.first));
    }
    grown.shades[i] = shade * Lerp(0.8f, 1.0f, deep);
  });
  return grown;
}

}  // namespace nanommo
