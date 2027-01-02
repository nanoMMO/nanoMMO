#include "client/ui/keys_page.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <string>

#include <imgui.h>
#include <raylib.h>

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/gamepad.h"
#include "client/platform/key_table.h"
#include "client/ui/key_names.h"
#include "client/ui/looks/dark.h"
#include "client/ui/menu.h"
#include "client/ui/theme.h"

namespace nanommo {

float KeysPage::Build(ImVec2 at, float wide, bool small, KeyTable& keys) {
  Listen(keys);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  const bool pad = PlayersPad().in_use();
  if (pad || !TouchScreen()) {
    at.y +=
        looks::Say(
            draw, fonts.text, Ui(16.0f), at, looks::kAsh,
            pad ? Tr("The left stick walks, and runs at the edge. The right "
                     "one turns the camera, and with LT held it zooms. Up, "
                     "Down, Left and Right are on the d-pad. In a window the "
                     "d-pad goes to a button, A presses it and B closes the "
                     "window. Start opens this menu, and LB and RB turn the "
                     "pages.")
                : Tr("Click an action and press the new key. The action "
                     "that had the key gets the old one in return."),
            std::min(wide, Ui(760.0f))) +
        Ui(18.0f);
  }
  const std::span<const KeyLine> lines = KeyLines();
  const std::size_t columns = small ? 1 : 2;
  const std::size_t each = (lines.size() + columns - 1) / columns;
  const float gap = Ui(56.0f);
  const float column = (wide - gap * static_cast<float>(columns - 1)) /
                       static_cast<float>(columns);
  float bottom = at.y;
  for (std::size_t i = 0; i < columns; ++i) {
    const float x = at.x + static_cast<float>(i) * (column + gap);
    float y = at.y;
    for (std::size_t k = i * each; k < std::min((i + 1) * each, lines.size());
         ++k) {
      const KeyLine& line = lines[k];
      const bool waits = line.action && line.action == waits_;
      const std::string name = waits         ? Tr("Press a key")
                               : line.action ? KeyName(*line.action)
                                             : Tr(line.gesture);
      const float tall =
          std::max(
              looks::Say(draw, fonts.bold, Ui(18.0f), {x, y},
                         waits ? looks::kVermilion : looks::kChalk, name,
                         column * 0.44f),
              looks::Say(draw, fonts.text, Ui(18.0f), {x + column * 0.48f, y},
                         looks::kAsh, Tr(line.does), column * 0.52f)) +
          Ui(16.0f);
      bool hovered = false;
      if (line.action) {
        const looks::PageRow row =
            looks::Row(line.does, {x, y - Ui(8.0f)}, {column, tall}, false);
        hovered = row.hovered;
        if (row.clicked) {
          waits_ = line.action;
          WaitForKey();
        }
      }
      y += tall;
      looks::Hairline(draw, {x, y - Ui(8.0f)}, {x + column, y - Ui(8.0f)},
                      Faded(hovered ? looks::kVermilion : looks::kChalk,
                            hovered ? 0.8f : 0.14f));
    }
    bottom = std::max(bottom, y);
  }
  if (keys != KeyTable()) {
    ImGui::SetCursorScreenPos({at.x, bottom + Ui(6.0f)});
    if (GameButton(N_("Back to the usual keys"))) {
      keys = {};
    }
    bottom += Ui(6.0f + kButtonHeight);
  }
  return bottom;
}

void KeysPage::Listen(KeyTable& keys) {
  const int frame = ImGui::GetFrameCount();
  // The page was closed or hidden since.
  if (built_ + 1 != frame) {
    waits_.reset();
  }
  built_ = frame;
  if (!waits_) {
    return;
  }
  if (IsKeyPressed(KEY_ESCAPE) || ImGui::IsMouseClicked(0) ||
      ImGui::IsMouseClicked(1)) {
    waits_.reset();
    return;
  }
  if (const std::optional<int> key = PressedKey()) {
    keys.Give(*waits_, *key);
    waits_.reset();
    return;
  }
  WaitForKey();
}

}  // namespace nanommo
