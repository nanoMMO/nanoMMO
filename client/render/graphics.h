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

  bool operator==(const GraphicsSettings&) const = default;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GRAPHICS_H_
