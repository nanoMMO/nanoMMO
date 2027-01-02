#include "client/ui/shelf.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <imgui.h>
#include "absl/strings/str_cat.h"

#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kPicture = 54.0f;
constexpr float kTop = 34.0f;
constexpr float kLine = 19.0f;
constexpr float kColumn = 372.0f;
constexpr float kGap = 26.0f;
constexpr float kButton = 84.0f;
constexpr int kInOneColumn = 5;

// Of the height of the screen, which ends the panel above the hotbar.
constexpr float kMost = 0.5f;

int Columns(int count) {
  const bool fits = ImGui::GetIO().DisplaySize.x > Ui(2.4f * kColumn);
  return count > kInOneColumn && fits ? 2 : 1;
}

float Across(int columns) {
  const auto gaps = static_cast<float>(columns - 1);
  return static_cast<float>(columns) * Ui(kColumn) + gaps * Ui(kGap);
}

}  // namespace

float ShelfWidth(int most) {
  return Across(Columns(most)) + 2.0f * ImGui::GetStyle().WindowPadding.x;
}

float Shelf::picture() { return Ui(kPicture); }

Shelf::Shelf(int count, int lines, int most)
    : columns_(Columns(std::max(count, most))),
      row_(Ui(kTop + static_cast<float>(lines) * kLine)) {
  const auto tall = [&](int wares) {
    const int rows = (wares + columns_ - 1) / columns_;
    return static_cast<float>(rows) * row_;
  };
  const float room = kMost * ImGui::GetIO().DisplaySize.y;
  ImGui::BeginChild("##shelf",
                    {0.0f, std::min(tall(std::max(count, most)), room)},
                    ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
  origin_ = ImGui::GetCursorScreenPos();
  ImGui::Dummy({1.0f, tall(count)});
}

Shelf::~Shelf() {
  looks::ShowMore();
  ImGui::EndChild();
}

ImVec2 Shelf::Next() {
  const int row = next_ / columns_;
  const int column = next_ % columns_;
  ++next_;
  under_price_ = 0.0f;
  at_ = {
      std::round(origin_.x + static_cast<float>(column) * Ui(kColumn + kGap)),
      std::round(origin_.y + static_cast<float>(row) * row_)};
  ImGui::SetCursorScreenPos(at_);
  return at_;
}

void Shelf::Describe(const std::string& name, const std::string& facts,
                     const std::string& has) const {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float left = at_.x + Ui(kPicture + 12.0f);
  const float room = Ui(kColumn - kPicture - kButton - 24.0f);
  ImFont* title = GetFonts().title;
  float size = Ui(25.0f);
  if (const float wide = looks::Extent(title, size, name).x; wide > room) {
    size *= room / wide;
  }
  looks::Say(draw, title, size, {left, at_.y - Ui(3.0f)}, looks::kChalk, name);
  ImFont* text = GetFonts().text;
  const float small = std::round(Ui(15.5f));
  const ImVec2 under{std::floor(left), std::floor(at_.y + Ui(25.0f))};
  looks::Say(draw, text, small, under, looks::kAsh,
             absl::StrCat(has, has.empty() || facts.empty() ? "" : ", ", facts),
             room);
  // Over the same words of the line. Say() would read them aloud twice.
  draw->AddText(text, small, under, looks::Readable(looks::kChalk), has.c_str(),
                nullptr, room);
}

void Shelf::Price(const std::string& text, ImU32 color) {
  ImFont* font = GetFonts().bold;
  const float size = Ui(16.0f);
  const float wide = looks::Extent(font, size, text).x;
  looks::Say(
      ImGui::GetWindowDrawList(), font, size,
      {at_.x + Ui(kColumn - kButton / 2.0f) - wide / 2.0f, at_.y - Ui(2.0f)},
      color, text);
  under_price_ = Ui(12.0f);
}

bool Shelf::Button(const char* label, bool enabled) const {
  ImGui::SetCursorScreenPos(
      {at_.x + Ui(kColumn - kButton),
       at_.y + Ui((kPicture - kButtonHeight) / 2.0f) + under_price_});
  return GameButton(label, Ui(kButton), false, enabled);
}

void Shelf::Note(const std::string& text) const {
  ImFont* font = GetFonts().text;
  const float size = Ui(16.0f);
  const ImVec2 extent = looks::Extent(font, size, text);
  looks::Say(ImGui::GetWindowDrawList(), font, size,
             {at_.x + Ui(kColumn - kButton / 2.0f) - extent.x / 2.0f,
              at_.y + (Ui(kPicture) - extent.y) / 2.0f},
             looks::kDust, text);
}

}  // namespace nanommo
