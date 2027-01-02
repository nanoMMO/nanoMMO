#include "client/figures/shells.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/solids.h"
#include "client/figures/straps.h"
#include "client/render/shade.h"
#include "client/render/steps.h"

namespace nanommo {

namespace {

constexpr float kSegment = 30.0f * DEG2RAD;
constexpr float kThinnest = 0.0005f;
constexpr unsigned int kDullSilver = 0x9A9DA6FF;

struct Pull {
  int bone = 0;
  float weight = 0.0f;
  // 1 for the left half alone, -1 for the right half.
  int side = 0;
};

struct Section {
  Vector3 middle{};
  Vector3 axis{};
  float width = 0.0f;
  float depth = 0.0f;
  float tilt = 0.0f;
  // Of the shell's sweep.
  float sweep = 1.0f;
  Color color{};
  std::vector<Pull> pulls;
};

float Eased(float from, float to, float value) {
  const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

// Surface by the turn round the axis, in radians from `facing`, and the
// distance along the rings, in model units.
class Surface {
 public:
  Surface(const Model& model, const figures::Part& part, float metre)
      : shell_(part.shell()), metre_(metre) {
    for (const figures::Ring& ring : shell_.rings()) {
      if (!Append(model, part, ring)) {
        sections_.clear();
        return;
      }
    }
    if (sections_.size() < 2) {
      sections_.clear();
      return;
    }
    for (std::size_t i = 0; i < sections_.size(); ++i) {
      const Section& above = sections_[i > 0 ? i - 1 : 0];
      const Section& below = sections_[std::min(i + 1, sections_.size() - 1)];
      sections_[i].axis =
          Vector3Normalize(Vector3Subtract(below.middle, above.middle));
      starts_.push_back(
          i == 0
              ? 0.0f
              : starts_.back() +
                    std::max(
                        std::hypot(Vector3Distance(sections_[i].middle,
                                                   sections_[i - 1].middle),
                                   sections_[i].width - sections_[i - 1].width),
                        kThinnest * metre_));
    }
    const auto [u, v] = Across(sections_[0].axis);
    const Vector3 facing =
        shell_.has_facing() ? Vector3{shell_.facing().x(), shell_.facing().y(),
                                      shell_.facing().z()}
                            : Vector3{0.0f, 0.0f, 1.0f};
    base_ =
        std::atan2(Vector3DotProduct(facing, v), Vector3DotProduct(facing, u));
    const float outward =
        sections_[0].middle.x + 0.1f * facing.x < -1e-4f ? -1.0f : 1.0f;
    const Vector3 onward = Vector3Subtract(Vector3Scale(v, std::cos(base_)),
                                           Vector3Scale(u, std::sin(base_)));
    way_ = onward.x * outward + 0.01f * onward.z < 0.0f ? -1.0f : 1.0f;
  }

  bool empty() const { return sections_.empty(); }
  bool closed() const { return shell_.sweep() <= 0.0f; }
  float half() const { return closed() ? PI : 0.5f * shell_.sweep() * DEG2RAD; }
  float length() const { return starts_.back(); }
  int lames() const { return std::max<int>(shell_.lames(), 1); }
  const std::vector<float>& starts() const { return starts_; }

  float Radius() const {
    float sum = 0.0f;
    for (const Section& section : sections_) {
      sum += 0.5f * (section.width + section.depth);
    }
    return sum / static_cast<float>(sections_.size());
  }

  float OfRing(float ring) const {
    const auto i = std::min(static_cast<std::size_t>(ring), starts_.size() - 2);
    return std::lerp(starts_[i], starts_[i + 1], ring - static_cast<float>(i));
  }

  Color ColorAt(float along) const { return sections_[SegmentOf(along)].color; }

  Vector3 AxisAt(float along) const { return Blend(along).axis; }
  Vector3 MiddleAt(float along) const { return Blend(along).middle; }

  // `off` is a distance from the surface.
  SkinSpot At(float turn, float along, int lame, float off) const {
    const float long_each = length() / static_cast<float>(lames());
    const float share =
        std::clamp(along / long_each - static_cast<float>(lame), 0.0f, 1.0f);
    const float middling = std::max(1.0f - std::abs(turn) / half(), 0.0f);
    along += metre_ * middling *
             (shell_.point() * share - shell_.peak() * (1.0f - share));
    off += metre_ *
           (shell_.flare() * share + shell_.ridge() * std::pow(middling, 1.5f));
    const Blended blended = Blend(along);
    const auto [u, v] = Across(blended.axis);
    const float angle = base_ + way_ * turn * blended.sweep;
    const float width = std::max(blended.width + off, kThinnest * metre_);
    const float depth = std::max(blended.depth + off, kThinnest * metre_);
    const Vector3 beside = Vector3Add(Vector3Scale(u, width * std::cos(angle)),
                                      Vector3Scale(v, depth * std::sin(angle)));
    SkinSpot spot{.at = Vector3Add(Vector3Add(blended.middle, beside),
                                   Vector3Scale(blended.axis,
                                                blended.tilt * std::cos(turn))),
                  .out = Vector3Normalize(beside)};
    Bind(along, beside.x / width, &spot);
    return spot;
  }

  // The lame at a distance along the rings.
  int LameAt(float along) const {
    return std::clamp(
        static_cast<int>(along / length() * static_cast<float>(lames())), 0,
        lames() - 1);
  }

  Vector3 NormalAt(float turn, float along, int lame) const {
    constexpr float kStep = 0.04f;
    const float step = 0.002f * metre_;
    const Vector3 round =
        Vector3Subtract(At(turn + kStep, along, lame, 0.0f).at,
                        At(turn - kStep, along, lame, 0.0f).at);
    const Vector3 down = Vector3Subtract(At(turn, along + step, lame, 0.0f).at,
                                         At(turn, along - step, lame, 0.0f).at);
    const Vector3 normal = Vector3Normalize(Vector3CrossProduct(round, down));
    return Vector3DotProduct(normal, At(turn, along, lame, 0.0f).out) < 0.0f
               ? Vector3Negate(normal)
               : normal;
  }

 private:
  struct Blended {
    Vector3 middle;
    Vector3 axis;
    float width;
    float depth;
    float tilt;
    float sweep;
  };

  bool Append(const Model& model, const figures::Part& part,
              const figures::Ring& ring) {
    const std::string& name = ring.bone().empty() ? part.bone() : ring.bone();
    const int bone = BoneNamed(model, name.c_str());
    if (bone < 0) {
      return false;
    }
    Section section{
        .middle = Vector3Add(
            model.skeleton.bindPose[bone].translation,
            Vector3Scale({ring.at().x(), ring.at().y(), ring.at().z()},
                         metre_)),
        .width = ring.width() * metre_,
        .depth = (ring.depth() > 0.0f ? ring.depth() : ring.width()) * metre_,
        .tilt = ring.tilt() * metre_,
        .sweep = closed() || ring.sweep() <= 0.0f
                     ? 1.0f
                     : ring.sweep() / shell_.sweep(),
        .color = GetColor(ring.color() != 0 ? ring.color() : part.color()),
        .pulls = {{.bone = bone, .weight = 1.0f - ring.share()}}};
    if (ring.share() > 0.0f) {
      std::string with = ring.with();
      const int second = BoneNamed(model, with.c_str());
      if (ring.split() && with.starts_with("Left")) {
        with.replace(0, 4, "Right");
      }
      const int third = BoneNamed(model, with.c_str());
      if (second < 0 || third < 0) {
        return false;
      }
      section.pulls.push_back({.bone = second,
                               .weight = ring.share(),
                               .side = ring.split() ? 1 : 0});
      if (ring.split()) {
        section.pulls.push_back(
            {.bone = third, .weight = ring.share(), .side = -1});
      }
    }
    sections_.push_back(std::move(section));
    return true;
  }

  std::size_t SegmentOf(float along) const {
    std::size_t i = 0;
    while (i + 2 < starts_.size() && along >= starts_[i + 1]) {
      ++i;
    }
    return i;
  }

  // Continues the first and the last segment past their ends.
  Blended Blend(float along) const {
    const std::size_t i = SegmentOf(along);
    const Section& a = sections_[i];
    const Section& b = sections_[i + 1];
    const float t = (along - starts_[i]) / (starts_[i + 1] - starts_[i]);
    return {.middle = Vector3Lerp(a.middle, b.middle, t),
            .axis = Vector3Normalize(
                Vector3Lerp(a.axis, b.axis, std::clamp(t, 0.0f, 1.0f))),
            .width = std::lerp(a.width, b.width, t),
            .depth = std::lerp(a.depth, b.depth, t),
            .tilt = std::lerp(a.tilt, b.tilt, std::clamp(t, 0.0f, 1.0f)),
            .sweep = std::lerp(a.sweep, b.sweep, std::clamp(t, 0.0f, 1.0f))};
  }

  // `side` is from -1 on the right to 1 on the left.
  void Bind(float along, float side, SkinSpot* spot) const {
    const std::size_t i = SegmentOf(along);
    const float t = std::clamp(
        (along - starts_[i]) / (starts_[i + 1] - starts_[i]), 0.0f, 1.0f);
    const float left = Eased(-0.5f, 0.5f, side);
    std::vector<std::pair<int, float>> pulls;
    for (const auto& [section, share] : {std::pair{&sections_[i], 1.0f - t},
                                         std::pair{&sections_[i + 1], t}}) {
      for (const Pull& pull : section->pulls) {
        const float of_side = pull.side > 0   ? left
                              : pull.side < 0 ? 1.0f - left
                                              : 1.0f;
        const float weight = share * pull.weight * of_side;
        const auto known =
            std::ranges::find(pulls, pull.bone, &std::pair<int, float>::first);
        if (known != pulls.end()) {
          known->second += weight;
        } else {
          pulls.emplace_back(pull.bone, weight);
        }
      }
    }
    std::ranges::sort(pulls, std::ranges::greater(),
                      &std::pair<int, float>::second);
    pulls.resize(spot->bones.size());
    float total = 0.0f;
    for (const auto& [bone, weight] : pulls) {
      total += weight;
    }
    for (std::size_t k = 0; k < pulls.size(); ++k) {
      spot->bones[k] = static_cast<unsigned char>(pulls[k].first);
      spot->weights[k] = pulls[k].second / total;
    }
  }

  const figures::Shell& shell_;
  float metre_;
  std::vector<Section> sections_;
  std::vector<float> starts_;
  float base_ = 0.0f;
  float way_ = 1.0f;
};

struct Lines {
  std::vector<float> at;
  // For the cell after each line.
  std::vector<bool> rim;
};

Lines Rows(const Surface& surface, int lame, float rim) {
  const float each = surface.length() / static_cast<float>(surface.lames());
  const float from = each * static_cast<float>(lame);
  const float to = from + each;
  const bool top = rim > 0.0f && lame == 0;
  const bool bottom = rim > 0.0f;
  const float first = from + (top ? rim : 0.0f);
  const float last = to - (bottom ? rim : 0.0f);
  Lines rows;
  if (top) {
    rows.at.push_back(from);
    rows.rim.push_back(true);
  }
  rows.at.push_back(first);
  rows.rim.push_back(false);
  const float close = 0.02f * each;
  for (const float ring : surface.starts()) {
    if (ring > first + close && ring < last - close) {
      rows.at.push_back(ring);
      rows.rim.push_back(false);
    }
  }
  rows.at.push_back(last);
  rows.rim.push_back(bottom);
  if (bottom) {
    rows.at.push_back(to);
    rows.rim.push_back(false);
  }
  return rows;
}

Lines Columns(const Surface& surface, int sides, float rim) {
  Lines columns;
  const float half = surface.half();
  const float trim =
      surface.closed() || rim <= 0.0f ? 0.0f : rim / surface.Radius();
  if (trim > 0.0f) {
    columns.at.push_back(-half);
    columns.rim.push_back(true);
  }
  for (int i = 0; i <= sides; ++i) {
    columns.at.push_back(
        std::lerp(-half + trim, half - trim, static_cast<float>(i) / sides));
    columns.rim.push_back(i == sides && trim > 0.0f);
  }
  if (trim > 0.0f) {
    columns.at.push_back(half);
    columns.rim.push_back(false);
  }
  return columns;
}

class Tailor {
 public:
  Tailor(const Surface& surface, const figures::Part& part, float metre)
      : surface_(surface),
        shell_(part.shell()),
        metre_(metre),
        sides_(SidesOf(surface, part.shell())),
        edge_(GetColor(shell_.rim_color() != 0 ? shell_.rim_color()
                                               : part.color())),
        made_of_(part.surface()) {}

  std::vector<SkinCorner> Cut() {
    for (int lame = 0; lame < surface_.lames(); ++lame) {
      Plate(lame);
    }
    for (const figures::Strap& strap : shell_.straps()) {
      Fasten(strap);
    }
    return std::move(corners_);
  }

 private:
  // Even, which puts a column in the middle.
  static int SidesOf(const Surface& surface, const figures::Shell& shell) {
    const int given = static_cast<int>(shell.sides());
    const int sides =
        given > 0
            ? given
            : static_cast<int>(std::lround(2.0f * surface.half() / kSegment));
    return std::max(sides + sides % 2, 2);
  }

  void Plate(int lame) {
    const float rim = shell_.rim() * metre_;
    const float thick = shell_.thickness() * metre_;
    const Lines rows = Rows(surface_, lame, rim);
    const Lines columns = Columns(surface_, sides_, rim);
    const int down = static_cast<int>(rows.at.size());
    const int across = static_cast<int>(columns.at.size());
    const int around = surface_.closed() ? across - 1 : across;
    const auto lay = [&](SkinSheet& sheet, float under) {
      std::vector<int> grid;
      for (int row = 0; row < down; ++row) {
        for (int column = 0; column < around; ++column) {
          const float in = column % 2 == 1 ? shell_.pleat() * metre_ : 0.0f;
          grid.push_back(sheet.Add(surface_.At(columns.at[column], rows.at[row],
                                               lame, -in - under)));
        }
      }
      return grid;
    };
    const auto spot = [&](const std::vector<int>& grid, int row, int column) {
      return grid[row * around + column % around];
    };
    const auto outward = [&](int row, int column) {
      const float along = 0.5f * (rows.at[row] + rows.at[row + 1]);
      const float turn = 0.5f * (columns.at[column] + columns.at[column + 1]);
      return Vector3Subtract(surface_.At(turn, along, lame, 0.0f).at,
                             surface_.MiddleAt(along));
    };
    const auto color = [&](int row, int column) {
      if (rows.rim[row] || columns.rim[column]) {
        return edge_;
      }
      return surface_.ColorAt(0.5f * (rows.at[row] + rows.at[row + 1]));
    };

    const auto turned = [&](int row, int column) {
      const auto at = [&](int down_to, int across_to) {
        return surface_.At(columns.at[across_to], rows.at[down_to], lame, 0.0f)
            .at;
      };
      return Vector3CrossProduct(
          Vector3Subtract(at(row + 1, column + 1), at(row, column)),
          Vector3Subtract(at(row + 1, column), at(row, column + 1)));
    };
    // One side for the whole plate. A cell on a narrow ridge can face the
    // middle.
    float side = 0.0f;
    for (int row = 0; row + 1 < down; ++row) {
      for (int column = 0; column + 1 < across; ++column) {
        side += Vector3DotProduct(turned(row, column), outward(row, column));
      }
    }
    const float way = side < 0.0f ? -1.0f : 1.0f;
    const auto facing = [&](int row, int column) {
      return Vector3Scale(turned(row, column), way);
    };

    SkinSheet outer;
    const std::vector<int> grid = lay(outer, 0.0f);
    for (int row = 0; row + 1 < down; ++row) {
      for (int column = 0; column + 1 < across; ++column) {
        const Vector3 out = facing(row, column);
        const int a = spot(grid, row, column);
        const int b = spot(grid, row, column + 1);
        const int c = spot(grid, row + 1, column + 1);
        const int d = spot(grid, row + 1, column);
        // Mirrored about the middle.
        if (column < across / 2) {
          outer.Add(a, b, c, d, out, color(row, column));
        } else {
          outer.Add(b, a, d, c, out, color(row, column));
        }
      }
    }
    outer.Take(made_of_, corners_);
    if (thick <= 0.0f) {
      return;
    }

    SkinSheet inner;
    const std::vector<int> under = lay(inner, thick);
    const std::vector<float>& rings = surface_.starts();
    for (int row = 0; row + 1 < down; ++row) {
      // The middle of a sleeve or a boot is out of sight.
      if (surface_.closed() && shell_.lining() == 0 &&
          rows.at[row] >= rings[1] &&
          rows.at[row + 1] <= rings[rings.size() - 2]) {
        continue;
      }
      for (int column = 0; column + 1 < across; ++column) {
        const Color lined = shell_.lining() != 0
                                ? GetColor(shell_.lining())
                                : Shade(color(row, column), 0.6f);
        inner.Add(spot(under, row, column), spot(under, row, column + 1),
                  spot(under, row + 1, column + 1),
                  spot(under, row + 1, column),
                  Vector3Negate(facing(row, column)), lined);
      }
    }
    inner.Take(made_of_, corners_);

    SkinSheet edges;
    const std::vector<int> over = lay(edges, 0.0f);
    const std::vector<int> below = lay(edges, thick);
    const auto ending = [&](int row, float way) {
      const Vector3 out = Vector3Scale(surface_.AxisAt(rows.at[row]), way);
      for (int column = 0; column + 1 < across; ++column) {
        edges.Add(spot(over, row, column), spot(over, row, column + 1),
                  spot(below, row, column + 1), spot(below, row, column), out,
                  edge_);
      }
    };
    ending(down - 1, 1.0f);
    if (lame == 0) {
      ending(0, -1.0f);
    }
    if (!surface_.closed()) {
      for (const int column : {0, across - 1}) {
        const int beside = column == 0 ? 1 : across - 2;
        for (int row = 0; row + 1 < down; ++row) {
          const float along = rows.at[row];
          const Vector3 out = Vector3Subtract(
              surface_.At(columns.at[column], along, lame, 0.0f).at,
              surface_.At(columns.at[beside], along, lame, 0.0f).at);
          edges.Add(spot(over, row, column), spot(over, row + 1, column),
                    spot(below, row + 1, column), spot(below, row, column), out,
                    edge_);
        }
      }
    }
    edges.Take(made_of_, corners_);
  }

  StrapPlace OnStrap(const figures::Strap& strap, float share) const {
    const auto turn = [&](float at) {
      return std::lerp(strap.from_turn(), strap.to_turn(), at) * DEG2RAD;
    };
    const float from = surface_.OfRing(strap.from_ring());
    const float to = surface_.OfRing(strap.to_ring());
    const auto spot = [&](float at) {
      const float along = std::lerp(from, to, at);
      return surface_.At(turn(at), along, surface_.LameAt(along), 0.0f);
    };
    const float along = std::lerp(from, to, share);
    StrapPlace place{.spot = spot(share),
                     .normal = surface_.NormalAt(turn(share), along,
                                                 surface_.LameAt(along))};
    place.along = Vector3Normalize(
        Vector3Subtract(spot(share + 0.01f).at, spot(share - 0.01f).at));
    place.side =
        Vector3Normalize(Vector3CrossProduct(place.normal, place.along));
    return place;
  }

  // Where the strap crosses the columns and the rings, which keeps it over the
  // faces of the shell.
  std::vector<float> Crossings(const figures::Strap& strap) const {
    std::vector<float> shares = {0.0f, 1.0f};
    const auto cross = [&](float from, float to, float step, float first) {
      if (std::abs(to - from) < 1e-4f) {
        return;
      }
      const float low = std::min(from, to);
      const float high = std::max(from, to);
      const float start = first + std::ceil((low - first) / step) * step;
      for (const float at : Steps(start, high, step)) {
        shares.push_back((at - from) / (to - from));
      }
    };
    const float half = surface_.half() * RAD2DEG;
    cross(strap.from_turn(), strap.to_turn(), 2.0f * half / sides_, -half);
    cross(strap.from_ring(), strap.to_ring(), 1.0f, 0.0f);
    std::ranges::sort(shares);
    const auto same = std::ranges::unique(
        shares, [](float a, float b) { return b - a < 0.01f; });
    shares.erase(same.begin(), same.end());
    shares.back() = 1.0f;
    return shares;
  }

  void Fasten(const figures::Strap& strap) {
    const float width = strap.width() * metre_;
    const float height = strap.height() * metre_;
    const Color metal =
        GetColor(strap.metal() != 0 ? strap.metal() : kDullSilver);
    if (width > 0.0f) {
      std::vector<StrapPlace> places;
      for (const float share : Crossings(strap)) {
        places.push_back(OnStrap(strap, share));
      }
      // The seams and the braid on cloth are cloth.
      const bool sewn = made_of_ == figures::CLOTH && strap.buckles().empty();
      LayStrap(places, width, height, GetColor(strap.color()),
               sewn ? figures::CLOTH : figures::LEATHER, corners_);
    }
    for (const float share : strap.buckles()) {
      AddBuckle(OnStrap(strap, share), width, height, metre_, metal, corners_);
    }
    for (uint32_t i = 0; i < strap.studs(); ++i) {
      const float share =
          (static_cast<float>(i) + 0.5f) / static_cast<float>(strap.studs());
      const float radius =
          strap.stud() > 0.0f ? strap.stud() * metre_ : 0.006f * metre_;
      AddStud(OnStrap(strap, share), radius, height, metal, corners_);
    }
  }

  const Surface& surface_;
  const figures::Shell& shell_;
  float metre_;
  int sides_;
  Color edge_;
  figures::Surface made_of_;
  std::vector<SkinCorner> corners_;
};

}  // namespace

std::vector<SkinCorner> Shell(const Model& model, const figures::Part& part,
                              float metre) {
  const Surface surface(model, part, metre);
  if (surface.empty()) {
    return {};
  }
  return Tailor(surface, part, metre).Cut();
}

}  // namespace nanommo
