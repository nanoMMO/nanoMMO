#include "client/render/finish.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include "client/render/style.h"
#include "client/scenery/far_land.h"

namespace nanommo {

void ShadeFinish(const Uniforms& shader, const RenderTexture2D& frame,
                 const Camera3D& camera, const Atmosphere& atmosphere,
                 float line_width, float aloft) {
  const auto wide = static_cast<float>(frame.texture.width);
  const auto high = static_cast<float>(frame.texture.height);
  shader.Set("depthMap", Texture2D{.id = frame.depth.id,
                                   .width = frame.texture.width,
                                   .height = frame.texture.height,
                                   .mipmaps = 1,
                                   .format = PIXELFORMAT_UNCOMPRESSED_R32});
  shader.Set("finishPixel", Vector2{1.0f / wide, 1.0f / high});
  const auto near = static_cast<float>(rlGetCullDistanceNear());
  const auto far = static_cast<float>(rlGetCullDistanceFar());
  const float tall = std::tan(camera.fovy * DEG2RAD / 2.0f);
  shader.Set("finishView", Vector3{near, far, 2.0f * tall / high});
  const Matrix seen = MatrixMultiply(
      GetCameraMatrix(camera),
      MatrixPerspective(camera.fovy * DEG2RAD, wide / high, near, far));
  shader.Set("finishBack", MatrixInvert(seen));
  const float scale = high / 1080.0f;
  shader.Set("finishLine",
             Vector4{kStyle.lines, std::max(line_width * scale, 1.0f),
                     kStyle.line_dark, kStyle.fold});
  constexpr float kFurther = 2.0f;
  shader.Set("finishReach", kStyle.line_reach * (1.0f + kFurther * aloft));
  shader.Set("finishFog",
             FogAloft({atmosphere.fog_near, atmosphere.fog_far}, aloft));
  const std::array<float, 3> key = InkOf(atmosphere, Ink::kKey);
  shader.Set("finishInk", Vector4{key[0], key[1], key[2],
                                  kStyle.line_ink * atmosphere.inked});
  shader.Set("finishPaper", kStyle.paper);
  shader.Set("finishSaturation", kStyle.saturation);
}

}  // namespace nanommo
