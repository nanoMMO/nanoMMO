#include "client/figures/strokes.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

namespace nanommo {

namespace {

constexpr float kBrightest = 4.0f;

uint8_t Byte(float share) {
  return static_cast<uint8_t>(
      std::lround(std::clamp(share, 0.0f, 1.0f) * 255.0f));
}

}  // namespace

Strokes::Strokes()
    : program_("strokes.vert", "strokes.frag"),
      light_(sizeof(Vertex), Attributes()),
      bent_(sizeof(Vertex), Attributes()),
      inked_(sizeof(Vertex), Attributes()) {
  Use({});
}

void Strokes::Clear() {
  corners_.clear();
  bends_.clear();
  inks_.clear();
}

void Strokes::Use(const How& how) {
  how_ = {static_cast<uint8_t>(how.style), Byte(how.bright / kBrightest),
          Byte(how.cover), Byte(how.seed)};
  hides_ = how.hides || how.style == Style::kInk;
}

void Strokes::Add(const Corner& a, const Corner& b, const Corner& c) {
  const auto style = static_cast<Style>(how_[0]);
  std::vector<Vertex>& into = style == Style::kBend ? bends_
                              : hides_              ? inks_
                                                    : corners_;
  for (const Corner& corner : {a, b, c}) {
    into.push_back({.at = corner.at,
                    .along = {corner.u, corner.v},
                    .color = corner.color,
                    .how = how_});
  }
}

void Strokes::Quad(const Corner& a, const Corner& b, const Corner& c,
                   const Corner& d) {
  Add(a, b, d);
  Add(a, d, c);
}

void Strokes::Strip(std::span<const Rib> ribs) {
  for (std::size_t i = 1; i < ribs.size(); ++i) {
    const Rib& a = ribs[i - 1];
    const Rib& b = ribs[i];
    if (a.color.a == 0 && b.color.a == 0) {
      continue;
    }
    Quad({Vector3Subtract(a.at, a.side), a.along, -1.0f, a.color},
         {Vector3Add(a.at, a.side), a.along, 1.0f, a.color},
         {Vector3Subtract(b.at, b.side), b.along, -1.0f, b.color},
         {Vector3Add(b.at, b.side), b.along, 1.0f, b.color});
  }
}

void Strokes::Sheet(Vector3 at, Vector3 across, Vector3 up, Color color) {
  const Vector3 low = Vector3Subtract(at, up);
  const Vector3 high = Vector3Add(at, up);
  Quad({Vector3Subtract(low, across), -1.0f, -1.0f, color},
       {Vector3Add(low, across), 1.0f, -1.0f, color},
       {Vector3Subtract(high, across), -1.0f, 1.0f, color},
       {Vector3Add(high, across), 1.0f, 1.0f, color});
}

void Strokes::BringForward(const Mark& since, const Viewpoint& sight,
                           const HiddenDepths& cover, float floor) {
  const auto bring = [&](std::span<Vertex> vertices) {
    for (Vertex& vertex : vertices) {
      const Vector3 way = Vector3Subtract(vertex.at, sight.eye);
      const float depth = Vector3DotProduct(way, sight.forward);
      if (vertex.at.y < floor || depth <= cover.front) {
        continue;
      }
      vertex.at = Vector3Add(
          sight.eye, Vector3Scale(way, Uncovered(depth, cover) / depth));
    }
  };
  bring(std::span(corners_).subspan(since.corners));
  bring(std::span(inks_).subspan(since.inks));
}

std::vector<VertexStream::Attribute> Strokes::Attributes() {
  return {{RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3, RL_FLOAT,
           offsetof(Vertex, at)},
          {RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD, 2, RL_FLOAT,
           offsetof(Vertex, along)},
          {RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4, RL_UNSIGNED_BYTE,
           offsetof(Vertex, color)},
          {RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT, 4, RL_UNSIGNED_BYTE,
           offsetof(Vertex, how)}};
}

void Strokes::DrawAll(const VertexStream& stream) const {
  rlEnableShader(program_.shader().id);
  program_.Set("mvp",
               MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
  stream.Draw();
  rlDisableShader();
}

void Strokes::Draw(const Atmosphere& atmosphere, float tall) {
  if (corners_.empty() && inks_.empty()) {
    return;
  }
  std::array<float, 3> light{};
  for (int c = 0; c < 3; ++c) {
    light[c] = atmosphere.ambient[c] + 0.6f * atmosphere.sunlight[c];
  }
  program_.Set("light", light);
  program_.Set("fogNear", atmosphere.fog_near);
  program_.Set("fogFar", atmosphere.fog_far);
  program_.Set("tall", tall);
  rlDrawRenderBatchActive();
  rlDisableBackfaceCulling();
  rlDisableDepthMask();
  rlSetBlendMode(RL_BLEND_ALPHA_PREMULTIPLY);
  if (!inks_.empty()) {
    rlColorMask(true, true, true, true);
    rlSetBlendFactorsSeparate(RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO,
                              RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
    inked_.Send(inks_.data(), static_cast<int>(inks_.size()));
    DrawAll(inked_);
    rlColorMask(true, true, true, false);
    rlSetBlendMode(RL_BLEND_ALPHA_PREMULTIPLY);
  }
  if (!corners_.empty()) {
    light_.Send(corners_.data(), static_cast<int>(corners_.size()));
    DrawAll(light_);
  }
  rlSetBlendMode(RL_BLEND_ALPHA);
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
}

void Strokes::DrawAhead() {
  corners_.assign(3, Vertex{});
  inks_.assign(3, Vertex{});
  Draw(Atmosphere{}, 1.0f);
  Clear();
}

void Strokes::DrawBends(unsigned int framebuffer) {
  if (framebuffer == 0 || bends_.empty()) {
    return;
  }
  rlDrawRenderBatchActive();
  const unsigned int frame = rlGetActiveFramebuffer();
  rlEnableFramebuffer(framebuffer);
  rlDisableBackfaceCulling();
  rlDisableDepthMask();
  // Written whole, as its alpha says what kind of bend it is.
  rlDisableColorBlend();
  bent_.Send(bends_.data(), static_cast<int>(bends_.size()));
  DrawAll(bent_);
  rlEnableColorBlend();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
  rlEnableFramebuffer(frame);
}

}  // namespace nanommo
