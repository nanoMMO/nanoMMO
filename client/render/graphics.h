#ifndef NANOMMO_CLIENT_RENDER_GRAPHICS_H_
#define NANOMMO_CLIENT_RENDER_GRAPHICS_H_

namespace nanommo {

/// How the world looks on its way to the screen, as the player sets it in the
/// settings window.
struct GraphicsSettings {
  bool bloom = true;
  /// The sun's light in bands, and outlines, like a cartoon. A look like that
  /// is the player's to choose, so it starts off.
  bool cel_shading = false;
  /// Smooths the world's edges, with FXAA.
  bool antialias = true;
  /// The sun across the sky and the night after it. Off, it's always the
  /// land's day.
  bool day_night = true;
  /// The server's weather: rain, snow, fire and mist, the fireflies, and their
  /// sounds. Off, the sky is always clear.
  bool weather = true;
  /// The sun's shadows, which the hills, the trees, the stones and the figures
  /// near the camera cast. Off, a figure has a dark patch under it.
  bool shadows = true;
  /// Shafts of the sun's light past the trees, through mist and over the hills.
  /// They cost more than the other passes, so phones and the browser start
  /// with them off.
  /// The haze in hollows and the light of fires and glows on what's near
  /// them, which phones and the browser start without too.
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
  bool light_shafts = false;
  bool soft_light = false;
#else
  bool light_shafts = true;
  bool soft_light = true;
#endif

  /// How strongly a heavy blow taken, or a boss's special, darkens the edges
  /// of the screen and splits its colours, from off at 0 to the most at 1.
  float heavy_blows = 1.0f;

  bool operator==(const GraphicsSettings&) const = default;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GRAPHICS_H_
