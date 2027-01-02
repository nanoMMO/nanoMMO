#include "client/ui/tips.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/i18n/translations.h"
#include "client/platform/key_table.h"
#include "client/ui/key_names.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kHeadingSize = 19.0f;
constexpr float kTipSize = 25.0f;
constexpr float kGap = 6.0f;
constexpr float kWidest = 820.0f;
constexpr float kSides = 24.0f;

constexpr std::array<Tip, 22> kLoading = {{
    {N_("Hold the key of Strike ($0) to chain three cuts. The third knocks a "
        "monster back."),
     true,
     {Action::kSlot1}},
    {N_("Hold $0 to jump higher, and let go early for a low jump."),
     true,
     {Action::kJump}},
    {N_("$0, or a key that walks tapped twice, dashes out of a monster's reach "
        "before its skill lands."),
     true,
     {Action::kDash}},
    {N_("A sweep or a stomp along the ground misses whoever is in the air as "
        "it lands.")},
    {N_("A monster stands still and glows before it uses its skill. Step away "
        "before it lands.")},
    {N_("What a monster drops lies on the ground around it. Press $0 beside "
        "it to pick it all up."),
     true,
     {Action::kUse}},
    {N_("Your loot is yours for a minute. After that, others can take it "
        "from the ground.")},
    {N_("Going up a level fills your health, even in the middle of a fight.")},
    {N_("A second weapon in the off hand adds half its damage to your blows.")},
    {N_("Keep the bones you find. Crafting turns them into swords, bucklers "
        "and potions.")},
    {N_("With a pickaxe in your bag, press $0 beside a crystal to mine it. "
        "Crafting ($1) makes the pickaxe from bones."),
     true,
     {Action::kUse, Action::kCrafting}},
    {N_("Foxgloves, fire lilies and glowcaps come off by hand, and make "
        "potions. Those you pick grow back after a few minutes.")},
    {N_("With a fishing rod in your bag, click the water to cast a line, and "
        "click again when the float dips."),
     true},
    {N_("Fish bite sooner as your level in Fishing goes up.")},
    {N_("Everyone who hurts the world boss enough gets separate loot, even "
        "those who fell in the fight.")},
    {N_("Type /loc in the chat to show others where you stand. A click on it "
        "pins the place on their map.")},
    {N_("Type /invite and a name to start a party, which holds up to 40.")},
    {N_("A duel stops at the last blow, and the loser lives. Type /duel and a "
        "name to ask for one.")},
    {N_("The Merchant in town sells pets. Put one in the pet slot, and it "
        "follows you.")},
    {N_("Type /roll in the chat, and let the dice settle it.")},
    {N_("Drag the skills you learn from the Skills page ($0) onto the "
        "hotbar."),
     true,
     {Action::kSkills}},
    {N_("Hold Shift and click an item in your bag to show it in the chat."),
     true},
}};

constexpr std::array<Tip, 8> kDeath = {{
    {N_("A monster stands still and glows before it uses its skill. Step away "
        "before it lands.")},
    {N_("A swing holds you in place until it ends. Let go of Strike as a "
        "monster starts to glow.")},
    {N_("A sweep or a stomp along the ground misses whoever is in the air as "
        "it lands.")},
    {N_("Monsters give up when you run far enough from their home.")},
    {N_("The armor you wear comes off the blows monsters land.")},
    {N_("Second Wind heals you in a fight, and a trainer can teach it to "
        "you.")},
    {N_("$0 drinks a potion in the middle of a fight. Keep a few in your bag."),
     true,
     {Action::kDrink}},
    {N_("Whatever was in your bag is still there when you come back.")},
}};

constexpr Tip kPotion = {N_("There are healing potions left in your bag. $0 "
                            "drinks one in the middle "
                            "of a fight."),
                         true,
                         {Action::kDrink}};

std::vector<std::string_view> Wrapped(ImFont* font, float size, float width,
                                      std::string_view text) {
  std::vector<std::string_view> lines;
  while (!text.empty()) {
    const char* end = font->CalcWordWrapPosition(
        size, text.data(), text.data() + text.size(), width);
    const auto length =
        std::max<std::size_t>(1, static_cast<std::size_t>(end - text.data()));
    lines.push_back(text.substr(0, length));
    text.remove_prefix(length);
    text.remove_prefix(std::min(text.find_first_not_of(' '), text.size()));
  }
  return lines;
}

void DrawCentred(ImDrawList* draw, ImFont* font, float size, float x, float y,
                 ImU32 color, float alpha, std::string_view text) {
  const float width = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.data(),
                                          text.data() + text.size())
                          .x;
  const ImVec2 at{x - width / 2.0f, y};
  draw->AddText(font, size, {at.x + 1.0f, at.y + 1.0f},
                Faded(IM_COL32_BLACK, 0.8f * alpha), text.data(),
                text.data() + text.size());
  draw->AddText(font, size, at, Faded(color, alpha), text.data(),
                text.data() + text.size());
}

}  // namespace

std::span<const Tip> LoadingTips() { return kLoading; }
std::span<const Tip> DeathTips() { return kDeath; }
const Tip& PotionTip() { return kPotion; }

void Tips::Follow(bool up, bool touch, const Tip* fitting) {
  if (up && !up_ && fitting != nullptr && fitting != shown_ &&
      !(touch && fitting->keys)) {
    shown_ = fitting;
  } else if (up && !up_) {
    std::size_t next = at_ ? *at_ + 1
                           : static_cast<std::size_t>(GetRandomValue(
                                 0, static_cast<int>(tips_.size()) - 1));
    for (std::size_t i = 0; i < tips_.size(); ++i) {
      next %= tips_.size();
      if (!touch || !tips_[next].keys) {
        break;
      }
      ++next;
    }
    at_ = next;
    shown_ = &tips_[next];
  }
  up_ = up;
}

std::string Tips::Words() const {
  return shown_ != nullptr ? Keyed(shown_->text, shown_->names) : "";
}

void DrawTip(ImDrawList* draw, ImFont* title, ImFont* text,
             const std::string& tip, float y, bool above, float alpha) {
  if (tip.empty() || alpha <= 0.0f) {
    return;
  }
  const float screen = ImGui::GetIO().DisplaySize.x;
  const float size = Ui(kTipSize);
  const float heading = Ui(kHeadingSize);
  const std::vector<std::string_view> lines = Wrapped(
      text, size, std::min(Ui(kWidest), screen - 2.0f * Ui(kSides)), tip);
  if (above) {
    y -= heading + Ui(kGap) + size * static_cast<float>(lines.size());
  }
  const float middle = screen / 2.0f;
  DrawCentred(draw, title, heading, middle, y, colors::kGold, alpha, Tr("Tip"));
  y += heading + Ui(kGap);
  for (const std::string_view line : lines) {
    DrawCentred(draw, text, size, middle, y, colors::kPaper, alpha, line);
    y += size;
  }
}

}  // namespace nanommo
