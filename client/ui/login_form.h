#ifndef NANOMMO_CLIENT_UI_LOGIN_FORM_H_
#define NANOMMO_CLIENT_UI_LOGIN_FORM_H_

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include "google/protobuf/repeated_field.h"

/// The parts of the login's form, which take the width of the column.
namespace nanommo::form {

/// Between ash and chalk, for a contrast of 4.5 in the lightest places.
inline constexpr ImU32 kLink = IM_COL32(214, 199, 171, 255);

/// Heights of texts, in points at scale 1.
inline constexpr float kSmall = 17.0f;
inline constexpr float kText = 21.0f;

/// The window is under 640 points high, where all parts are lower.
bool Tight();

/// Points at scale 1, and 0.55 of them while it's Tight().
void Space(float points);

float WidthLeft();

/// Text wrapped at the column's width.
void Line(ImFont* font, float size, ImU32 color, const std::string& text);

void Heading(const std::string& text);

/// The last item is under the mouse, held or picked with the keyboard.
bool Pointed();

/// True on Enter. `wrong` gives it a red edge.
bool Field(const char* id, const char* hint, std::span<char> text, bool wrong,
           ImGuiInputTextFlags flags = 0);

/// The one main button of a step. `id` is stable, `text` is translated.
bool MainButton(const char* id, const std::string& text, bool enabled = true);

struct Link {
  const char* id;
  std::string text;
};

/// Of the text of a link, in pixels.
float LinkWidth(const std::string& text);
bool LinkButton(const Link& link);

/// Quiet text buttons, spread over the width of the column. Those that don't
/// fit on one line go on more, from the left. Returns the id of the clicked
/// one.
std::string_view LinkRow(const std::vector<Link>& links);

/// A label on the left, with `room` for the control at the cursor. Call
/// EndRow() after the control.
struct LabelRow {
  ImVec2 at;
  float tall = 0.0f;
  float room = 0.0f;
};

LabelRow BeginRow(const char* label);
void EndRow(const LabelRow& row);

/// Goes through `names` with arrows. Hidden for a single one, as the other
/// rows are. Labels are untranslated.
void Stepper(const char* label, const std::vector<std::string>& names,
             uint32_t* at);

/// `palette` is in 0xRRGGBBAA.
void Swatches(const char* label,
              const google::protobuf::RepeatedField<uint32_t>& palette,
              uint32_t* at, bool by_lightness = false);

}  // namespace nanommo::form

#endif  // NANOMMO_CLIENT_UI_LOGIN_FORM_H_
