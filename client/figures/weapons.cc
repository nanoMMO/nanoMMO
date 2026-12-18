#include "client/figures/weapons.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include "client/figures/swords.h"
#include "common/content/weapons.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
constexpr float kPi = std::numbers::pi_v<float>;

// The corners of a square bar's side are this much further out than its
// middle.
constexpr float kCorner = std::numbers::sqrt2_v<float>;

// A colour a share of the way to black, or past 1 toward white.
Color Shade(Color color, float share) {
  const auto by = [share](unsigned char c) {
    const float to =
        share <= 1.0f ? static_cast<float>(c) * share
                      : static_cast<float>(c) +
                            (255.0f - static_cast<float>(c)) * (share - 1.0f);
    return static_cast<unsigned char>(std::clamp(to, 0.0f, 255.0f));
  };
  return {by(color.r), by(color.g), by(color.b), color.a};
}

// A four-cornered face, as two triangles facing away from inside, leaving
// out a triangle with no area, as where a blade narrows to its point.
void AddQuad(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
             Vector3 d, Vector3 inside, Color color) {
  for (const auto& [p, q, r] :
       {std::array<Vector3, 3>{a, b, c}, std::array<Vector3, 3>{a, c, d}}) {
    if (Vector3Length(Vector3CrossProduct(Vector3Subtract(q, p),
                                          Vector3Subtract(r, p))) > 1e-9f) {
      AddFacing(faces, p, q, r, inside, color);
    }
  }
}

// A point across a sheet of steel, in the plane of its flat, and half how
// thick the sheet is there, on each side of the flat.
struct Across {
  float x;
  float y;
  float thick;
};

// A sheet of steel, such as an axe's blade, from rows of points across it,
// each from its back to its edge, which the rows run along. The points from
// edge_from on take the edge's colour. The back is closed, unless it's
// hidden against a shaft or a twin sheet.
void AddSheet(std::vector<Face>& faces,
              const std::vector<std::vector<Across>>& rows,
              std::size_t edge_from, Color steel, Color edge, bool back) {
  const auto front = [](const Across& at) {
    return Vector3{at.x, at.y, at.thick};
  };
  const auto behind = [](const Across& at) {
    return Vector3{at.x, at.y, -at.thick};
  };
  const auto flat = [](const Across& at) { return Vector3{at.x, at.y, 0.0f}; };
  const auto middle = [&](const Across& a, const Across& b, const Across& c,
                          const Across& d) {
    return Vector3Scale(
        Vector3Add(Vector3Add(flat(a), flat(b)), Vector3Add(flat(c), flat(d))),
        0.25f);
  };
  const std::size_t columns = rows.front().size();
  for (std::size_t i = 0; i + 1 < rows.size(); ++i) {
    const std::vector<Across>& low = rows[i];
    const std::vector<Across>& high = rows[i + 1];
    for (std::size_t j = 0; j + 1 < columns; ++j) {
      const Color color = j + 1 > edge_from ? edge : steel;
      const Vector3 inside = middle(low[j], low[j + 1], high[j], high[j + 1]);
      AddQuad(faces, front(low[j]), front(low[j + 1]), front(high[j + 1]),
              front(high[j]), inside, color);
      AddQuad(faces, behind(low[j]), behind(low[j + 1]), behind(high[j + 1]),
              behind(high[j]), inside, color);
    }
    if (back) {
      AddQuad(faces, front(low[0]), front(high[0]), behind(high[0]),
              behind(low[0]), middle(low[0], low[1], high[0], high[1]), steel);
    }
  }
  // Its two ends, facing away from the rows next to them.
  for (const auto& [end, next] :
       {std::pair{std::size_t{0}, std::size_t{1}},
        std::pair{rows.size() - 1, rows.size() - 2}}) {
    for (std::size_t j = 0; j + 1 < columns; ++j) {
      const Vector3 inside = middle(rows[end][j], rows[end][j + 1],
                                    rows[next][j], rows[next][j + 1]);
      AddQuad(faces, front(rows[end][j]), front(rows[end][j + 1]),
              behind(rows[end][j + 1]), behind(rows[end][j]), inside,
              j + 1 > edge_from ? edge : steel);
    }
  }
}

// The faces from `from` on, turned and moved by the matrix.
void Move(std::vector<Face>& faces, std::size_t from, const Matrix& by) {
  for (std::size_t k = from; k < faces.size(); ++k) {
    Face& face = faces[k];
    face.a = Vector3Transform(face.a, by);
    face.b = Vector3Transform(face.b, by);
    face.c = Vector3Transform(face.c, by);
  }
}

// A ball of so many sides round y and so many bands from its bottom to its
// top, low-poly.
void AddBall(std::vector<Face>& faces, Vector3 at, float radius, int sides,
             int bands, Color color) {
  std::vector<Vector3> path;
  std::vector<Vector2> radii;
  for (int k = 0; k <= bands; ++k) {
    const float angle = kPi * (1.0f - static_cast<float>(k) / bands);
    const float across = std::max(radius * std::sin(angle), radius * 0.01f);
    path.push_back({at.x, at.y + radius * std::cos(angle), at.z});
    radii.push_back({across, across});
  }
  AddBar(faces, path, radii, sides, 0.0f,
         std::vector<Color>(static_cast<std::size_t>(bands), color));
}

// A round bar up y, of rings at heights with radii, each stretch in its
// colour.
struct Ring {
  float y;
  float radius;
  Color color;
};
void AddPost(std::vector<Face>& faces, const std::vector<Ring>& rings,
             int sides, float turn = 0.0f) {
  std::vector<Vector3> path;
  std::vector<Vector2> radii;
  std::vector<Color> colors;
  for (std::size_t k = 0; k < rings.size(); ++k) {
    path.push_back({0.0f, rings[k].y, 0.0f});
    radii.push_back({rings[k].radius, rings[k].radius});
    if (k + 1 < rings.size()) {
      colors.push_back(rings[k].color);
    }
  }
  AddBar(faces, path, radii, sides, turn, colors);
}

// Turns of wrapping, from `from` up as far as each turn takes, round a grip
// as thick as radius, which the rings go on to.
void Wrap(std::vector<Ring>& rings, float from, int turns, float each,
          float radius, Color wrap) {
  for (int k = 0; k < turns; ++k) {
    const float y = from + each * static_cast<float>(k);
    rings.push_back({y + each * 0.12f, radius, Shade(wrap, 0.66f)});
    rings.push_back({y + each * 0.3f, radius * 1.22f, wrap});
    rings.push_back({y + each * 0.7f, radius * 1.22f, wrap});
    rings.push_back({y + each * 0.88f, radius, Shade(wrap, 0.66f)});
  }
}

// A spike from its foot to its tip, as wide as width at its foot, of four
// sides, its outer half in the colour of its point.
void AddSpike(std::vector<Face>& faces, Vector3 foot, Vector3 tip, float width,
              Color steel, Color point) {
  const Vector3 waist = Vector3Lerp(foot, tip, 0.45f);
  AddBar(faces, {foot, waist, tip},
         {{width / 2.0f, width / 2.0f},
          {width * 0.32f, width * 0.32f},
          {width * 0.02f, width * 0.02f}},
         4, kTurn / 8.0f, {steel, point});
}

// A flat blade either side of a midrib, its half-width at each share of
// its length, from y = from as long as length, thickest along the rib.
void AddLeaf(std::vector<Face>& faces, float from, float length, float rib,
             float (*half)(float), float width, Color steel, Color edge) {
  constexpr int kRows = 14;
  for (const float side : {-1.0f, 1.0f}) {
    std::vector<std::vector<Across>> rows;
    for (int k = 0; k <= kRows; ++k) {
      const float t = static_cast<float>(k) / kRows;
      const float y = from + t * length;
      const float w = side * width / 2.0f * half(t);
      const float thick = rib * (1.0f - 0.85f * t);
      rows.push_back({{0.0f, y, thick},
                      {w * 0.5f, y, thick * 0.6f},
                      {w * 0.78f, y, thick * 0.3f},
                      {w, y, 0.0f}});
    }
    AddSheet(faces, rows, 2, steel, edge, false);
  }
}

}  // namespace

std::vector<Face> ForgePolearm(const items::Polearm& given, float length) {
  const items::Polearm polearm = Filled(given);
  const Color wood = GetColor(polearm.wood());
  const Color steel = GetColor(polearm.steel());
  const Color edge = GetColor(polearm.edge());
  const Color band = GetColor(polearm.band());
  const float r = polearm.shaft() / 2.0f;
  const float head = polearm.head_length();
  const float width = polearm.head_width();
  const float head_from = length - head;
  const float socket_from = head_from - polearm.socket();
  const float butt = polearm.butt();
  std::vector<Face> faces;

  // The butt, a cap over the shaft's foot, or a spike past it when it's
  // longer than the shaft is thick.
  if (butt > 0.0f) {
    if (butt > polearm.shaft()) {
      AddPost(faces,
              {{0.0f, r * 0.12f, band},
               {butt * 0.75f, r * 1.05f, band},
               {butt, r * 1.2f, band}},
              4, kTurn / 8.0f);
    } else {
      AddPost(faces,
              {{0.0f, r * 0.95f, band},
               {butt * 0.3f, r * 1.18f, band},
               {butt, r * 1.18f, band}},
              8);
    }
  }

  // The shaft, up into the socket, with its bands spread down it from under
  // the socket, 12 cm apart at the most.
  const float shaft_to = socket_from + std::min(0.01f, polearm.socket());
  std::vector<Ring> shaft{{butt, r, wood}};
  const auto bands = static_cast<int>(polearm.bands());
  const float apart =
      std::min(0.12f, (socket_from - butt) / static_cast<float>(bands + 1));
  const float band_half = std::min(0.012f, apart * 0.4f);
  for (int k = bands; k >= 1; --k) {
    const float y = socket_from - apart * static_cast<float>(k);
    shaft.push_back({y - band_half, r, band});
    shaft.push_back({y - band_half * 0.85f, r * 1.2f, band});
    shaft.push_back({y + band_half * 0.85f, r * 1.2f, band});
    shaft.push_back({y + band_half, r, wood});
  }
  shaft.push_back({shaft_to, r, wood});
  AddPost(faces, shaft, 8);

  // The socket, a sleeve narrowing up to the head, with a collar at its
  // foot.
  if (polearm.socket() > 0.0f) {
    const float s = polearm.socket();
    AddPost(faces,
            {{socket_from, r * 1.32f, band},
             {socket_from + std::min(0.016f, s * 0.2f), r * 1.32f, band},
             {socket_from + std::min(0.022f, s * 0.3f), r * 1.12f, band},
             {head_from + 0.004f, r * 0.82f, band}},
            8);
  }

  // The tassel, strands hanging from a tie round the socket's foot.
  const float hang = std::min(polearm.tassel(), socket_from - butt - 0.04f);
  if (hang > 0.01f) {
    const Color tassel = GetColor(polearm.tassel_color());
    const float tie = socket_from - 0.006f;
    AddPost(faces,
            {{tie - 0.018f, r * 1.25f, tassel},
             {tie - 0.012f, r * 1.55f, tassel},
             {tie, r * 1.4f, tassel}},
            8);
    // A tuft of strands close round the shaft, each a little longer or
    // shorter than the next, which a horse's hair would be.
    constexpr int kStrands = 14;
    for (int k = 0; k < kStrands; ++k) {
      const float angle = kTurn * static_cast<float>(k) / kStrands;
      const Vector3 out{std::cos(angle), 0.0f, std::sin(angle)};
      const float length_of =
          hang * (0.8f + 0.2f * std::sin(static_cast<float>(k) * 2.7f));
      AddBar(
          faces,
          {Vector3Add({0.0f, tie - 0.012f, 0.0f}, Vector3Scale(out, r * 1.1f)),
           Vector3Add({0.0f, tie - 0.35f * length_of, 0.0f},
                      Vector3Scale(out, r * 1.35f + hang * 0.05f)),
           Vector3Add({0.0f, tie - length_of, 0.0f},
                      Vector3Scale(out, r * 1.2f + hang * 0.09f))},
          {{0.011f, 0.007f}, {0.012f, 0.007f}, {0.004f, 0.003f}}, 4, 0.0f,
          {tassel, Shade(tassel, 0.78f)});
    }
  }

  // The head.
  switch (polearm.head()) {
    case items::Polearm::HEAD_BROAD:
      AddLeaf(
          faces, head_from, head, std::max(width * 0.06f, 0.006f),
          [](float t) {
            return t < 0.1f ? 0.55f + 4.5f * t
                            : std::pow(1.0f - (t - 0.1f) / 0.9f, 0.85f);
          },
          width, steel, edge);
      break;
    case items::Polearm::HEAD_SPIKE:
      AddPost(faces,
              {{head_from, width * 0.38f * kCorner, steel},
               {head_from + head * 0.08f, width * 0.5f * kCorner, steel},
               {head_from + head * 0.4f, width * 0.36f * kCorner, steel},
               {head_from + head * 0.85f, width * 0.12f * kCorner,
                Shade(steel, 1.3f)},
               {length, 0.0006f, steel}},
              4, kTurn / 8.0f);
      break;
    case items::Polearm::HEAD_HALBERD: {
      // A spike up the middle.
      const float spike = std::max(0.03f, width * 0.13f);
      AddPost(faces,
              {{head_from, spike * 0.5f * kCorner, steel},
               {head_from + head * 0.45f, spike * 0.5f * kCorner, steel},
               {head_from + head * 0.8f, spike * 0.3f * kCorner,
                Shade(steel, 1.3f)},
               {length, 0.0006f, steel}},
              4, kTurn / 8.0f);
      // The blade on +x, its edge taller than its back, its tips ahead.
      const float low = head_from + 0.02f;
      const float high = head_from + head * 0.42f;
      constexpr int kRows = 9;
      std::vector<std::vector<Across>> rows;
      for (int k = 0; k <= kRows; ++k) {
        const float u = static_cast<float>(k) / kRows;
        const float across = 2.0f * u - 1.0f;
        const Across back{spike * 0.45f, low + u * (high - low), 0.009f};
        const Across out{width * (0.9f + 0.1f * across * across),
                         low - 0.12f * head + u * (high - low + 0.2f * head),
                         0.0f};
        std::vector<Across> row;
        for (const auto& [f, thick] :
             {std::pair{0.0f, 0.009f}, std::pair{0.35f, 0.0075f},
              std::pair{0.7f, 0.0055f}, std::pair{0.86f, 0.003f},
              std::pair{1.0f, 0.0f}}) {
          row.push_back({back.x + (out.x - back.x) * f,
                         back.y + (out.y - back.y) * std::pow(f, 1.5f), thick});
        }
        rows.push_back(row);
      }
      AddSheet(faces, rows, 3, steel, edge, true);
      // And a hook on -x, curving down.
      const float hook = head_from + head * 0.28f;
      AddBar(faces,
             {{-spike * 0.3f, hook, 0.0f},
              {-width * 0.25f, hook + 0.006f, 0.0f},
              {-width * 0.42f, hook - 0.02f, 0.0f},
              {-width * 0.5f, hook - 0.075f, 0.0f}},
             {{0.024f, 0.008f},
              {0.018f, 0.007f},
              {0.009f, 0.005f},
              {0.001f, 0.001f}},
             4, kTurn / 8.0f, {steel, steel, Shade(steel, 1.3f)});
      break;
    }
    case items::Polearm::HEAD_GLAIVE: {
      // A blade with its back on -x and its edge on +x, curving back toward
      // -x up to its point.
      constexpr int kRows = 16;
      std::vector<std::vector<Across>> rows;
      for (int k = 0; k <= kRows; ++k) {
        const float t = static_cast<float>(k) / kRows;
        const float bend = -width * 0.9f * std::pow(t, 2.2f);
        const float spine = bend - width * 0.22f * (1.0f - t);
        const float out = bend + width * 0.8f * (0.5f + 0.9f * t) *
                                     (1.0f - std::pow(t, 2.5f));
        const float y = head_from + t * head;
        const float thick = 0.008f * (1.0f - 0.65f * t);
        std::vector<Across> row;
        for (const auto& [f, share] :
             {std::pair{0.0f, 1.0f}, std::pair{0.45f, 0.8f},
              std::pair{0.75f, 0.4f}, std::pair{1.0f, 0.0f}}) {
          row.push_back({spine + (out - spine) * f, y, thick * share});
        }
        rows.push_back(row);
      }
      AddSheet(faces, rows, 2, steel, edge, true);
      break;
    }
    default:
      // A leaf, widest a third of the way up, and narrowing to its point,
      // with a ridge up its rib.
      AddLeaf(
          faces, head_from, head, std::max(width * 0.09f, 0.007f),
          [](float t) {
            return t < 0.32f
                       ? 0.35f + 0.65f * std::sin(t / 0.32f * kPi / 2.0f)
                       : std::pow(std::max(0.0f, std::cos((t - 0.32f) / 0.68f *
                                                          kPi / 2.0f)),
                                  0.8f);
          },
          width, steel, edge);
      break;
  }
  return faces;
}

std::vector<Face> ForgeAxe(const items::Axe& given, float length) {
  const items::Axe axe = Filled(given);
  const Color wood = GetColor(axe.wood());
  const Color steel = GetColor(axe.steel());
  const Color edge = GetColor(axe.edge());
  const Color wrap = GetColor(axe.wrap());
  const float r = axe.haft() / 2.0f;
  const float bit = axe.bit();
  // The eye round the haft's top, and the head's middle, low enough that
  // the blade's upper tip is at the top.
  const float eye = std::max(0.07f, bit * 0.42f);
  const float middle = length - std::max(bit / 2.0f, eye / 2.0f + 0.02f);
  std::vector<Face> faces;

  // The haft, with a knob at its foot, its grip wrapped above it, and its
  // top through the eye.
  std::vector<Ring> haft{{0.0f, r * 1.15f, Shade(wood, 0.8f)},
                         {0.022f, r * 1.3f, Shade(wood, 0.8f)},
                         {0.04f, r, wood}};
  // As many turns as fit under the head.
  const int wraps =
      std::clamp(static_cast<int>((middle - eye - 0.04f) / 0.032f), 0,
                 static_cast<int>(axe.wraps()));
  Wrap(haft, 0.04f, wraps, 0.032f, r, wrap);
  haft.push_back({0.04f + 0.032f * static_cast<float>(wraps), r, wood});
  haft.push_back({middle + eye / 2.0f + 0.016f, r * 0.95f, wood});
  AddPost(faces, haft, 8);

  // The eye, a block of steel round the haft.
  const float cheek = 0.016f;
  AddBar(faces,
         {{0.0f, middle - eye / 2.0f, 0.0f},
          {0.0f, middle - eye / 2.0f + 0.006f, 0.0f},
          {0.0f, middle + eye / 2.0f - 0.006f, 0.0f},
          {0.0f, middle + eye / 2.0f, 0.0f}},
         {{r + 0.008f, cheek * 1.05f},
          {r + 0.012f, cheek * 1.15f},
          {r + 0.012f, cheek * 1.15f},
          {r + 0.008f, cheek * 1.05f}},
         8, 0.0f, {steel, steel, steel});

  // A blade on +x, and a second on -x.
  const int blades = static_cast<int>(axe.blades());
  for (int b = 0; b < blades; ++b) {
    const float side = b == 0 ? 1.0f : -1.0f;
    constexpr int kRows = 10;
    std::vector<std::vector<Across>> rows;
    for (int k = 0; k <= kRows; ++k) {
      const float u = static_cast<float>(k) / kRows;
      const Across back{side * (r + 0.006f), middle + (u - 0.5f) * eye * 0.9f,
                        cheek};
      const Across out{
          side * (axe.reach() + axe.curve() * std::sin(kPi * u)),
          middle + (u - 0.5f) * bit - axe.beard() * std::pow(1.0f - u, 3.0f),
          0.0f};
      std::vector<Across> row;
      for (const auto& [f, thick] :
           {std::pair{0.0f, cheek}, std::pair{0.3f, cheek * 0.8f},
            std::pair{0.6f, cheek * 0.55f}, std::pair{0.82f, cheek * 0.28f},
            std::pair{1.0f, 0.0f}}) {
        row.push_back({back.x + (out.x - back.x) * f,
                       back.y + (out.y - back.y) * std::pow(f, 1.6f), thick});
      }
      rows.push_back(row);
    }
    AddSheet(faces, rows, 3, steel, edge, false);
  }

  // Behind a single blade, a spike, or a short poll.
  if (blades == 1) {
    if (axe.spike() > 0.0f) {
      const float spike = axe.spike();
      AddBar(
          faces,
          {{-r, middle, 0.0f},
           {-(r + spike * 0.5f), middle - spike * 0.06f, 0.0f},
           {-(r + spike), middle - spike * 0.2f, 0.0f}},
          {{eye * 0.36f, cheek}, {eye * 0.2f, cheek * 0.7f}, {0.001f, 0.001f}},
          4, kTurn / 8.0f, {steel, Shade(steel, 1.3f)});
    } else {
      AddBar(faces, {{-r, middle, 0.0f}, {-(r + 0.03f), middle, 0.0f}},
             {{eye * 0.34f * kCorner, cheek * kCorner},
              {eye * 0.3f * kCorner, cheek * 0.9f * kCorner}},
             4, kTurn / 8.0f, {steel});
    }
  }
  return faces;
}

std::vector<Face> ForgeMace(const items::Mace& given, float length) {
  const items::Mace mace = Filled(given);
  const Color wood = GetColor(mace.wood());
  const Color steel = GetColor(mace.steel());
  const Color wrap = GetColor(mace.wrap());
  const Color edge = GetColor(mace.edge());
  const float r = mace.haft() / 2.0f;
  const float size = mace.size();
  const float spike = mace.spike();
  const float head_from = length - HeadHeight(mace);
  std::vector<Face> faces;

  // The haft, with a pommel of steel at its foot and its grip wrapped above
  // it, up into the head.
  AddPost(faces,
          {{0.0f, r * 1.2f, steel},
           {0.018f, r * 1.6f, steel},
           {0.034f, r * 1.45f, steel},
           {0.046f, r * 0.95f, steel}},
          8);
  std::vector<Ring> haft{{0.046f, r, wood}};
  const int wraps = std::clamp(static_cast<int>((head_from - 0.1f) / 0.034f), 0,
                               static_cast<int>(mace.wraps()));
  Wrap(haft, 0.05f, wraps, 0.034f, r, wrap);
  haft.push_back({0.05f + 0.034f * static_cast<float>(wraps), r, wood});
  haft.push_back({head_from + 0.02f, r * 1.05f, wood});
  AddPost(faces, haft, 8);
  // A collar of steel under the head.
  AddPost(faces,
          {{head_from - 0.03f, r * 1.1f, steel},
           {head_from - 0.022f, r * 1.4f, steel},
           {head_from - 0.004f, r * 1.4f, steel},
           {head_from + 0.004f, r * 1.1f, steel}},
          8);

  switch (mace.head()) {
    case items::Mace::HEAD_FLANGED: {
      const float tall = HeadHeight(mace);
      const float core = size * 0.3f;
      AddPost(faces,
              {{head_from, r * 1.2f, steel},
               {head_from + tall * 0.1f, core, steel},
               {head_from + tall * 0.86f, core, steel},
               {length - 0.022f, core * 0.65f, steel},
               {length, core * 0.2f, steel}},
              8);
      const auto flanges = static_cast<int>(mace.points());
      for (int k = 0; k < flanges; ++k) {
        const std::size_t from = faces.size();
        constexpr int kRows = 7;
        std::vector<std::vector<Across>> rows;
        for (int i = 0; i <= kRows; ++i) {
          const float v = static_cast<float>(i) / kRows;
          const float y = head_from + tall * (0.12f + 0.78f * v);
          const float out =
              core + spike * (v < 0.62f ? 0.35f + 0.65f * v / 0.62f
                                        : 1.0f - 0.7f * (v - 0.62f) / 0.38f);
          rows.push_back({{core * 0.6f, y, 0.008f},
                          {core + (out - core) * 0.6f, y, 0.0065f},
                          {out, y, 0.002f}});
        }
        AddSheet(faces, rows, 2, steel, edge, false);
        Move(faces, from,
             MatrixRotateY(kTurn * static_cast<float>(k) /
                           static_cast<float>(flanges)));
      }
      break;
    }
    case items::Mace::HEAD_SPIKED: {
      const float radius = size / 2.0f;
      const auto spikes = static_cast<int>(mace.points());
      const Vector3 at{0.0f, length - (spikes > 0 ? spike : 0.0f) - radius,
                       0.0f};
      AddBall(faces, at, radius, 10, 7, steel);
      // One straight up, and the rest spread over the ball by the golden
      // angle, leaving out its underside, where the haft goes in.
      const float width = radius * 0.6f;
      for (int k = 0; k < spikes; ++k) {
        Vector3 out{0.0f, 1.0f, 0.0f};
        if (k > 0) {
          const float y = 0.8f - 1.4f * (static_cast<float>(k) - 0.5f) /
                                     static_cast<float>(spikes - 1);
          const float around = std::sqrt(std::max(0.0f, 1.0f - y * y));
          const float angle = 2.39996f * static_cast<float>(k);
          out = {around * std::cos(angle), y, around * std::sin(angle)};
        }
        AddSpike(faces, Vector3Add(at, Vector3Scale(out, radius * 0.75f)),
                 Vector3Add(at, Vector3Scale(out, radius + spike)), width,
                 steel, edge);
      }
      break;
    }
    default: {
      // A block across the haft, with a face flaring at each end, or a beak
      // on -x, and a spike on top.
      const float side = size * 0.42f;
      const float half = size / 2.0f;
      const float middle = head_from + side / 2.0f;
      const auto block = [&](float x, float share) {
        return std::pair{Vector3{x, middle, 0.0f},
                         Vector2{side / 2.0f * share * kCorner,
                                 side / 2.0f * share * kCorner}};
      };
      std::vector<std::pair<Vector3, Vector2>> path;
      if (mace.points() >= 1) {
        path = {
            {{-(half + spike), middle - spike * 0.3f, 0.0f}, {0.001f, 0.001f}},
            {{-half * 0.7f, middle - spike * 0.05f, 0.0f},
             {side * 0.3f * kCorner, side * 0.3f * kCorner}},
            block(-half * 0.2f, 0.86f)};
      } else {
        path = {block(-half, 0.92f), block(-half * 0.85f, 1.0f),
                block(-half * 0.65f, 0.86f)};
      }
      for (const auto& ring : {block(half * 0.65f, 0.86f),
                               block(half * 0.85f, 1.0f), block(half, 0.92f)}) {
        path.push_back(ring);
      }
      std::vector<Vector3> points;
      std::vector<Vector2> radii;
      for (const auto& [point, radius] : path) {
        points.push_back(point);
        radii.push_back(radius);
      }
      // Its striking faces, or its beak's point, in the edge's colour.
      std::vector<Color> colors(points.size() - 1, steel);
      colors.front() = edge;
      colors.back() = edge;
      AddBar(faces, points, radii, 4, kTurn / 8.0f, colors);
      if (mace.points() > 2) {
        AddSpike(faces, {0.0f, middle + side * 0.4f, 0.0f},
                 {0.0f, length, 0.0f}, side * 0.6f, steel, edge);
      }
      break;
    }
  }
  return faces;
}

std::vector<Face> ForgeStaff(const items::Staff& given, float length) {
  const items::Staff staff = Filled(given);
  const Color wood = GetColor(staff.wood());
  const Color prong = GetColor(staff.prong());
  const float r = staff.shaft() / 2.0f;
  const float size = staff.size();
  const bool crystal = staff.gem() == items::Staff::GEM_CRYSTAL;
  const float gem = crystal ? size * 2.4f : size;
  const float cup = length - HeadHeight(staff);
  const float gem_from = length - gem;
  std::vector<Face> faces;

  // The strands of the shaft, twisted round each other, or one strand,
  // which spirals as it twists and wanders a little when it doesn't, with
  // knots bulging out along it.
  const auto strands = static_cast<int>(staff.strands());
  const float twist = staff.twist();
  const float out =
      strands == 1 ? (twist > 0.0f ? r * 0.45f : 0.0f) : r * 0.55f;
  const float thick = strands == 1 ? r : r * 0.62f;
  const int rings = std::clamp(static_cast<int>(twist * 12.0f), 24, 240);
  const float shaft_to = cup + 0.012f;
  const auto knots = static_cast<int>(staff.knots());
  for (int s = 0; s < strands; ++s) {
    std::vector<Vector3> path;
    std::vector<Vector2> radii;
    for (int k = 0; k <= rings; ++k) {
      const float y = shaft_to * static_cast<float>(k) / rings;
      const float angle =
          kTurn * (twist * y / shaft_to + static_cast<float>(s) / strands);
      Vector3 at{out * std::cos(angle), y, out * std::sin(angle)};
      if (strands == 1 && twist <= 0.0f) {
        at.x = r * 0.3f * std::sin(y * 7.3f);
        at.z = r * 0.25f * std::sin(y * 5.1f + 1.0f);
      }
      float bulge = 1.0f;
      for (int n = 1; n <= knots; ++n) {
        const float knot = shaft_to * static_cast<float>(n) / (knots + 1);
        const float off = (y - knot) / 0.03f;
        bulge += 0.55f * std::exp(-off * off);
      }
      // Narrower at the foot.
      const float foot = std::min(1.0f, 0.75f + y * 2.5f);
      path.push_back(at);
      radii.push_back({thick * bulge * foot, thick * bulge * foot});
    }
    AddBar(faces, path, radii, 6, static_cast<float>(s),
           std::vector<Color>(static_cast<std::size_t>(rings), wood));
  }

  // The cup the gem sits in.
  AddPost(faces,
          {{cup, r * 1.15f, prong},
           {cup + 0.012f, r * 1.5f, prong},
           {cup + 0.024f, std::max(r * 1.3f, size * 0.22f), prong},
           {gem_from + gem * 0.12f, size * 0.36f, prong}},
          8);

  // The prongs, curling up round the gem from the cup.
  const auto prongs = static_cast<int>(staff.prongs());
  const float half = size / 2.0f;
  const std::array<float, 4> up = crystal
                                      ? std::array{0.1f, 0.28f, 0.45f, 0.58f}
                                      : std::array{0.1f, 0.35f, 0.65f, 0.88f};
  const std::array<float, 4> reach{0.62f, 1.12f, 1.1f, 0.72f};
  for (int k = 0; k < prongs; ++k) {
    const float angle = kTurn * static_cast<float>(k) / prongs + 0.3f;
    const Vector3 toward{std::cos(angle), 0.0f, std::sin(angle)};
    std::vector<Vector3> path;
    path.reserve(up.size());
    for (std::size_t i = 0; i < up.size(); ++i) {
      path.push_back(Vector3Add({0.0f, gem_from + gem * up[i], 0.0f},
                                Vector3Scale(toward, half * reach[i])));
    }
    AddBar(faces, path,
           {{0.008f, 0.008f},
            {0.0075f, 0.0075f},
            {0.006f, 0.006f},
            {0.002f, 0.002f}},
           4, 0.0f, {prong, prong, Shade(prong, 1.25f)});
  }
  return faces;
}

std::vector<Face> ForgeGem(const items::Staff& given, float length) {
  const items::Staff staff = Filled(given);
  const Color color = GetColor(staff.gem_color());
  const float size = staff.size();
  std::vector<Face> faces;
  if (staff.gem() == items::Staff::GEM_CRYSTAL) {
    const float gem = size * 2.4f;
    const float from = length - gem;
    AddPost(faces,
            {{from, 0.0008f, color},
             {from + gem * 0.28f, size / 2.0f, Shade(color, 1.15f)},
             {from + gem * 0.7f, size / 2.0f, color},
             {length, 0.0008f, color}},
            6);
  } else {
    AddBall(faces, {0.0f, length - size / 2.0f, 0.0f}, size / 2.0f, 10, 6,
            color);
  }
  return faces;
}

}  // namespace nanommo
