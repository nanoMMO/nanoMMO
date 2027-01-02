#ifndef NANOMMO_CLIENT_FIGURES_STROKES_H_
#define NANOMMO_CLIENT_FIGURES_STROKES_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/cover.h"
#include "client/figures/vertex_stream.h"
#include "client/render/program.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

/// Light, ink and fire, gathered through a frame and drawn in one call.
class Strokes {
 public:
  /// strokes.frag has them in the same order.
  enum class Style : uint8_t {
    kGlow,
    /// A ball of light, by a quad's u and v from -1 to 1.
    kSoft,
    /// A brush's, wet in the middle and dry at the end.
    kBrush,
    kFlame,
    kSpark,
    /// The night sky behind a tear, whatever the hour.
    kRift,
    kFrost,
    kWind,
    /// A black hole in a disk of light, by u and v as kSoft.
    kVoid,
    /// Lit by the land's light and gives off none.
    kDust,
    /// Bends what's behind it, the way the red and the green say.
    kBend,
    /// Burnt ground, by u and v from -1 to 1 across the star.
    kSoot,
    /// One flat tone by the land's light, whose ends the bristles part.
    kInk,
  };

  struct How {
    Style style = Style::kGlow;
    /// Times the color, up to 4.
    float bright = 3.0f;
    /// From 0, added to what's behind it, to 1, over it.
    float cover = 1.0f;
    /// From 0 to 1.
    float seed = 0.0f;
    /// Hides the outlines of what's behind it, as kInk does.
    bool hides = false;
  };

  /// Across a strip, whose v goes from -1 at one side to 1 at the other.
  struct Rib {
    Vector3 at;
    /// From the middle to the side.
    Vector3 side;
    /// In meters along the strip.
    float along = 0.0f;
    /// The alpha is how much of it is left.
    Color color = WHITE;
  };

  struct Corner {
    Vector3 at;
    float u = 0.0f;
    float v = 0.0f;
    Color color = WHITE;
  };

  Strokes();

  void Clear();

  /// For what's added next.
  void Use(const How& how);

  void Add(const Corner& a, const Corner& b, const Corner& c);
  /// a and b are across from c and d.
  void Quad(const Corner& a, const Corner& b, const Corner& c, const Corner& d);
  void Strip(std::span<const Rib> ribs);
  /// With across and up from the middle to the sides.
  void Sheet(Vector3 at, Vector3 across, Vector3 up, Color color);

  /// How much has been added, for BringForward().
  struct Mark {
    std::size_t corners = 0;
    std::size_t inks = 0;
  };
  Mark mark() const { return {corners_.size(), inks_.size()}; }
  /// Moves what was added since the mark toward the eye, out of the cover. It
  /// keeps the place and the size in the picture. What is lower than `floor`
  /// stays on the ground.
  void BringForward(const Mark& since, const Viewpoint& sight,
                    const HiddenDepths& cover, float floor);

  bool bends() const { return !bends_.empty(); }
  int triangles() const {
    return static_cast<int>(corners_.size() + inks_.size()) / 3;
  }

  /// Inside BeginMode3D, after what's solid. `tall` is the frame's height in
  /// pixels. The ink clears the frame's alpha, the mask of the outlines, which
  /// are for what is behind it.
  void Draw(const Atmosphere& atmosphere, float tall);
  /// Strokes and ink without an area, for a DryRun. Clears the others.
  void DrawAhead();
  /// Into the framebuffer that PostProcess bends the frame by.
  void DrawBends(unsigned int framebuffer);

  const Program& program() const { return program_; }

 private:
  struct Vertex {
    Vector3 at;
    Vector2 along;
    Color color;
    std::array<uint8_t, 4> how;
  };

  static std::vector<VertexStream::Attribute> Attributes();
  void DrawAll(const VertexStream& stream) const;

  Program program_;
  std::vector<Vertex> corners_;
  std::vector<Vertex> bends_;
  std::vector<Vertex> inks_;
  std::array<uint8_t, 4> how_{};
  bool hides_ = false;
  VertexStream light_;
  VertexStream bent_;
  VertexStream inked_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_STROKES_H_
