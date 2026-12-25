#include "client/render/offscreen.h"

#include <vector>

namespace nanommo {

std::ostream& operator<<(std::ostream& out, const Pixel& pixel) {
  return out << "rgba(" << pixel.r << ", " << pixel.g << ", " << pixel.b << ", "
             << pixel.a << ")";
}

Offscreen::Offscreen(int width, int height)
    : target_(LoadRenderTexture(width, height)) {}

Offscreen::~Offscreen() { UnloadRenderTexture(target_); }

void Offscreen::Render(const Renderer& renderer) {
  BeginTextureMode(target_);
  renderer.Draw();
  EndTextureMode();
}

void Offscreen::RenderPreview(const Renderer& renderer, const Figure& figure,
                              const Camera3D& camera) {
  BeginTextureMode(target_);
  renderer.DrawPreview(figure, camera);
  EndTextureMode();
}

void Offscreen::RenderPreview(const Renderer& renderer,
                              const std::vector<Figure>& figures, Fx& fx,
                              const Terrain& ground, const Camera3D& camera) {
  BeginTextureMode(target_);
  renderer.DrawPreview(figures, fx, ground, camera);
  EndTextureMode();
}

Pixel Offscreen::ReadPixel(int x, int y) const {
  Image image = LoadImageFromTexture(target_.texture);
  // OpenGL has the bottom row first.
  ImageFlipVertical(&image);
  const Color color = GetImageColor(image, x, y);
  UnloadImage(image);
  return {color.r, color.g, color.b, color.a};
}

}  // namespace nanommo
