#ifndef NANOMMO_CLIENT_RENDER_OFFSCREEN_H_
#define NANOMMO_CLIENT_RENDER_OFFSCREEN_H_

#include <cstdint>
#include <ostream>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/fx.h"
#include "client/render/renderer.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct Pixel {
  int r = 0;
  int g = 0;
  int b = 0;
  int a = 0;

  bool operator==(const Pixel&) const = default;
};

std::ostream& operator<<(std::ostream& out, const Pixel& pixel);

class Offscreen {
 public:
  Offscreen(int width, int height);
  ~Offscreen();

  Offscreen(const Offscreen&) = delete;
  Offscreen& operator=(const Offscreen&) = delete;

  void Render(const Renderer& renderer);

  void RenderPreview(const Renderer& renderer, const Figure& figure,
                     const Camera3D& camera);
  void RenderPreview(const Renderer& renderer,
                     const std::vector<Figure>& figures, Fx& fx,
                     const Terrain& ground, const Camera3D& camera);

  Texture2D texture() const { return target_.texture; }

  Pixel ReadPixel(int x, int y) const;

 private:
  RenderTexture2D target_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_OFFSCREEN_H_
