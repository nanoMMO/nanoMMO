#ifndef NANOMMO_CLIENT_RENDER_GRAPHICS_H_
#define NANOMMO_CLIENT_RENDER_GRAPHICS_H_

namespace nanommo {

/// Density and draw distance of the grass.
enum class GrassDetail { kLow, kHigh };

/// What the renderer draws. Quality sets all of it, and the stats for nerds
/// turn single parts off.
struct Drawing {
  bool bloom = true;
  bool antialias = true;
  /// Off draws a dark disc below figures instead.
  bool shadows = true;
  bool light_shafts = true;
  bool soft_light = true;
  bool reflections = true;
  GrassDetail grass = GrassDetail::kHigh;

  bool operator==(const Drawing&) const = default;
};

enum class Quality { kLow, kMedium, kHigh };

Drawing DrawingOf(Quality quality);

/// Graphics options of the settings window.
struct GraphicsSettings {
  /// Lower default on phones and in the browser.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
  Quality quality = Quality::kMedium;
#else
  Quality quality = Quality::kHigh;
#endif

  /// Strength of the vignette, chromatic aberration and camera shake of heavy
  /// hits, [0, 1].
  float heavy_blows = 1.0f;

  bool operator==(const GraphicsSettings&) const = default;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GRAPHICS_H_
