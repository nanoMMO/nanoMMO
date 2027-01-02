// What App reads aloud.

#include <algorithm>
#include <cstddef>
#include <deque>
#include <ranges>
#include <string>
#include <vector>

#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/app/app.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/render/picking.h"
#include "client/ui/chat_window.h"
#include "client/ui/events_window.h"
#include "client/ui/narrator.h"
#include "client/ui/told.h"

namespace nanommo {

namespace {

using About = Narrator::About;

/// Percent, rounded up to one of a few steps, so that a fight isn't read blow
/// by blow.
int Step(const Figure& figure) {
  const float share = 100.0f * static_cast<float>(figure.health) /
                      static_cast<float>(std::max(figure.max_health, 1));
  for (const int step : {10, 25, 50, 75}) {
    if (share <= static_cast<float>(step)) {
      return step;
    }
  }
  return 100;
}

std::string Spoken(const cinema::Line& line) {
  return line.who().empty() ? line.text()
                            : absl::StrCat(line.who(), ": ", line.text());
}

}  // namespace

void App::ReadAloud() {
  const Told told = TakeTold();
  const AccessSettings& access = settings_.access;
  const bool aloud = access.read_aloud.value_or(system_.screen_reader);
  // The page has the lines for a screen reader in either case.
  narrator_.Set(
      aloud || OnThePage(),
      {.aloud = aloud,
       .speed = access.read_speed,
       .language =
           settings_.ui.language.empty() ? "en" : settings_.ui.language});
  if (IsKeyPressed(KEY_LEFT_CONTROL) || IsKeyPressed(KEY_RIGHT_CONTROL)) {
    narrator_.Hush();
  }
  // A page has the name of the control that opened it.
  if (told.window != told.focus) {
    narrator_.Follow(About::kWindow, told.window);
  }
  // Without words for a frame in which the page scrolls.
  if (told.control == 0 || !told.focus.empty()) {
    narrator_.Follow(About::kFocus, told.focus, told.control);
  }
  const cinema::Line* line =
      cinema_.playing() ? cinema_.reel().line() : nullptr;
  narrator_.Follow(About::kTalk, line != nullptr ? Spoken(*line) : told.talk);
  narrator_.Follow(About::kHint, told.hint);
  if (now_.in_world) {
    ReadWorld(*session_.connection());
  }
  narrator_.Update();
}

void App::ReadWorld(const Link& connection) {
  const std::vector<Figure>& figures = renderer_.figures();
  const auto picked = std::ranges::find_if(figures, [this](const Figure& f) {
    return Picked(f, target_, target_player_);
  });
  if (picked == figures.end()) {
    narrator_.Follow(About::kTarget, "");
    narrator_.Follow(About::kWound, "");
  } else {
    narrator_.Follow(
        About::kTarget,
        absl::StrCat(picked->name, ", ",
                     absl::Substitute(Tr("Level $0"), picked->level)),
        picked->id);
    const int left = Step(*picked);
    narrator_.Follow(
        About::kWound,
        // Translators: Read aloud in a fight. $0 is the name of the target, $1
        // the health in percent.
        left < 100 ? absl::Substitute(Tr("$0 is at $1%"), picked->name, left)
                   : "",
        picked->id);
  }
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you != figures.end()) {
    const int left = Step(*you);
    narrator_.Follow(About::kHealth,
                     now_.dead ? death_screen_.cause()
                     // Translators: Read aloud in a fight. $0 is in percent.
                     : left <= 50
                         ? absl::Substitute(Tr("Your health is at $0%"), left)
                         : "");
  }
  narrator_.Follow(About::kBanner, announcements_.Words());
  const std::deque<protocol::Chat>& lines = connection.chat();
  const std::size_t fresh = ChatWindow::Unread(lines, read_);
  for (const protocol::Chat& line :
       lines | std::views::drop(lines.size() - fresh)) {
    const bool news = IsEvent(line);
    if (!line.earlier() && (news || settings_.access.read_chat) &&
        (you == figures.end() || line.name() != you->name)) {
      narrator_.Say(news ? About::kNews : About::kChat,
                    SpokenLine(line, content_));
    }
  }
  if (!lines.empty()) {
    read_ = lines.back();
  }
}

}  // namespace nanommo
