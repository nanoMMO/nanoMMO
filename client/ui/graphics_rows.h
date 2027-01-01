#ifndef NANOMMO_CLIENT_UI_GRAPHICS_ROWS_H_
#define NANOMMO_CLIENT_UI_GRAPHICS_ROWS_H_

#include <functional>
#include <string>
#include <vector>

#include "client/render/graphics.h"

namespace nanommo {

/// A choice of the graphics options, for the settings tab and the login screen
/// to build in their looks.
struct GraphicsRow {
  /// Untranslated.
  const char* name;
  std::vector<std::string> choices;
  int chosen = 0;
  std::function<void(GraphicsSettings&, int)> choose;
};

std::vector<GraphicsRow> GraphicsRows(const GraphicsSettings& graphics);

/// Takes a choice of a row as the player's, if it's another one.
void ChooseGraphics(GraphicsSettings& graphics, const GraphicsRow& row,
                    int chosen);

/// Says whose pick the settings are.
std::string GraphicsNote(const GraphicsSettings& graphics);

/// Such as "Low, 60%, 30 fps".
std::string Summary(const GraphicsSettings& graphics);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GRAPHICS_ROWS_H_
