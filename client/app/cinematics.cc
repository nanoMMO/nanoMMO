// The cinematics of the app, see client/cinematics/cinema.h.
#include "common/content/cinematics.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/status.h"

#include "client/app/app.h"
#include "client/cinematics/prologue.h"
#include "client/i18n/names.h"
#include "client/net/viewer.h"
#include "client/platform/gamepad.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

// Seconds for which nothing else goes on before a cinematic starts, to read the
// last words of a quest.
constexpr float kQuiet = 0.8f;

// Meters. A monster that fights within them holds a cinematic up.
constexpr float kFightsWithin = 14.0f;

// Meters in front of the camera, where the sounds are heard from.
constexpr float kEars = 3.0f;

QuestProgress ProgressOf(const protocol::Quests& quests, uint32_t level) {
  return {.on = {quests.on().begin(), quests.on().end()},
          .done = {quests.done().begin(), quests.done().end()},
          .flags = {quests.flags().begin(), quests.flags().end()},
          .level = static_cast<int>(level)};
}

const protocol::Player* YouIn(const protocol::World& world) {
  const auto you =
      std::ranges::find(world.players(), world.you(), &protocol::Player::id);
  return you != world.players().end() ? &*you : nullptr;
}

bool Fights(const Figure& figure) {
  return figure.monster && (figure.to == protocol::MOTION_ATTACK ||
                            figure.to == protocol::MOTION_SKILL ||
                            figure.to == protocol::MOTION_RUN);
}

}  // namespace

const cinematics::Cinematic* App::DueCinematic(const Link& connection) const {
  const protocol::Quests& quests = connection.quests();
  const protocol::Player* you = YouIn(connection.world());
  // Revision 0 means that the quests haven't arrived.
  if (you == nullptr || quests.revision() == 0) {
    return nullptr;
  }
  std::vector<const cinematics::Cinematic*> here;
  for (const auto& [id, cinematic] : content_.cinematics) {
    // With --watch, each start of the client is a new character.
    const bool again = cinematic.new_character() && args_.watch;
    if (!again && !watched_.contains(id) &&
        cinematic.land() == Lands()[land_].name) {
      here.push_back(&cinematic);
    }
  }
  if (here.empty()) {
    return nullptr;
  }
  const QuestProgress progress = ProgressOf(quests, you->level());
  const auto due =
      std::ranges::find_if(here, [&](const cinematics::Cinematic* cinematic) {
        return StartsFor(*cinematic, content_.quests, progress);
      });
  return due != here.end() ? *due : nullptr;
}

bool App::Quiet() const {
  const std::vector<Figure>& figures = renderer_.figures();
  const auto you = std::ranges::find_if(figures, &Figure::you);
  return you != figures.end() && you->to == protocol::MOTION_IDLE &&
         !loading_.covering() && !session_.moving() && !threshold_.taken() &&
         death_screen_.dark() <= 0.0f && !Writing() && !swims_ && !lobby_ &&
         target_player_ == 0 && !windows_.game_menu.open() &&
         windows_.TalksTo() == 0 &&
         std::ranges::none_of(figures, [you](const Figure& each) {
           return Fights(each) &&
                  Vector3Distance(each.position, you->position) < kFightsWithin;
         });
}

void App::DirectCinematic(Link& connection) {
  if (auto* viewer = dynamic_cast<Viewer*>(&connection)) {
    Screen(*viewer);
    return;
  }
  if (cinema_.playing()) {
    const protocol::Player* you = YouIn(connection.world());
    const int health = you != nullptr ? static_cast<int>(you->health()) : 0;
    SteerCinematic(health < health_then_);
    health_then_ = health;
    return;
  }
  if (std::exchange(sheltered_, false)) {
    protocol::Input over = sent_;
    over.set_watch(0);
    connection.Send(over);
  }
  if (!cinema_.idle()) {
    return;
  }
  const cinematics::Cinematic* asked = nullptr;
  if (const uint32_t again = windows_.quest_log.TakeReplay(); again != 0) {
    const auto found = content_.cinematics.find(again);
    asked = found != content_.cinematics.end() ? &found->second : nullptr;
    windows_.game_menu.Close();
  }
  if (asked != nullptr) {
    StartCinematic(connection, *asked);
    return;
  }
  const cinematics::Cinematic* due = DueCinematic(connection);
  const bool quiet = due != nullptr && Quiet();
  quiet_for_ = quiet ? quiet_for_ + window_.step() : 0.0f;
  // Out of the loading screen, without a look at the game in between.
  const bool arrives = quiet && loading_.lifts();
  if (arrives || quiet_for_ >= kQuiet) {
    protocol::Input watch = sent_;
    watch.set_watch(due->id());
    connection.Send(watch);
    sheltered_ = true;
    StartCinematic(connection, *due);
    if (arrives && cinema_.playing()) {
      cinema_.JumpTo(0);
    }
  }
}

void App::SteerCinematic(bool hurt) {
  if (now_.escape || hurt) {
    cinema_.Skip();
  } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
             PlayersPad().Pressed(Action::kJump)) {
    cinema_.Next();
  }
  now_.escape = false;
}

bool App::PlayPrologue() {
  // Seconds. The first frame of a land takes longer.
  constexpr float kLongest = 0.05f;
  if (prologue_ == Prologue::kOver) {
    return false;
  }
  if (prologue_ == Prologue::kDue) {
    if (loading_.covered()) {
      SettleLogin();
      loading_.Lift();
    }
    if (!loading_.lifts()) {
      return true;
    }
    prologue_ = StartPrologue() ? Prologue::kPlays : Prologue::kOver;
  }
  if (cinema_.playing()) {
    SteerCinematic(false);
    ShowCinematic({}, *terrain_, std::min(window_.step(), kLongest));
  } else {
    // Fades to the login, which has set the sky.
    cinema_.Update(window_.step(), now_.layout.portrait, nerd_.look(), {});
  }
  if (!cinema_.playing()) {
    settings_.prologue_seen = true;
    login_drawn_ = true;
  }
  if (cinema_.idle()) {
    prologue_ = Prologue::kOver;
  }
  return ShowsPrologue();
}

bool App::StartPrologue() {
  const auto found =
      std::ranges::find_if(content_.cinematics, [this](const auto& entry) {
        return entry.second.new_character() &&
               entry.second.land() == Lands()[land_].name;
      });
  if (found == content_.cinematics.end()) {
    return false;
  }
  cinematics::Cinematic prologue =
      PrologueOf(Translated(found->second, content_.npcs));
  if (prologue.shots().empty()) {
    return false;
  }
  if (const absl::Status started =
          cinema_.Start(std::move(prologue), content_, *terrain_, nullptr);
      !started.ok()) {
    std::cerr << "nanommo client: " << started << "\n";
    return false;
  }
  cinema_.JumpTo(0);
  return true;
}

void App::StartCinematic(const Link& connection,
                         const cinematics::Cinematic& cinematic) {
  quiet_for_ = 0.0f;
  watched_.insert(cinematic.id());
  const protocol::Player* you = YouIn(connection.world());
  health_then_ = you != nullptr ? static_cast<int>(you->health()) : 0;
  cinematics::Cinematic scene = Translated(cinematic, content_.npcs);
  if (cinematic.new_character() &&
      std::exchange(settings_.prologue_seen, true)) {
    scene = ArrivalOf(std::move(scene));
  }
  if (scene.shots().empty()) {
    return;
  }
  if (const absl::Status started =
          cinema_.Start(std::move(scene), content_, *terrain_, you);
      !started.ok()) {
    std::cerr << "nanommo client: " << started << "\n";
    return;
  }
  while (windows_.CloseTop()) {
  }
  nerd_.Close();
  destination_.reset();
  LetGo();
}

void App::Screen(Viewer& viewer) {
  const Viewer::Screening& wanted = viewer.screening();
  const auto found = content_.cinematics.find(wanted.cinematic);
  if (found == content_.cinematics.end()) {
    cinema_.Stop();
    return;
  }
  const bool again = cinema_.idle() && viewer.playing().repeats;
  if (wanted.start != screened_ || again) {
    const int shot = again ? 0 : wanted.shot;
    screened_ = wanted.start;
    if (const absl::Status started =
            cinema_.Start(Translated(found->second, content_.npcs), content_,
                          *terrain_, nullptr);
        started.ok()) {
      cinema_.JumpTo(shot);
    } else {
      std::cerr << "nanommo client: " << started << "\n";
    }
  }
  viewer.Reached(cinema_.reel().shot());
}

bool App::ShowCinematic(const protocol::Sky& sky, const Terrain& terrain,
                        float seconds) {
  // Those that a shot has set come after them.
  renderer_.set_sky(sky, {});
  cinema_.Update(seconds, now_.layout.portrait, nerd_.look(),
                 {now_.here.x, now_.here.z});
  if (!cinema_.showing()) {
    return false;
  }
  renderer_.OpenGates(land_, flags_);
  const Camera3D& eye = renderer_.camera();
  const Vector3 ears = Vector3Add(
      eye.position,
      Vector3Scale(Vector3Normalize(Vector3Subtract(eye.target, eye.position)),
                   kEars));
  if (now_.in_world) {
    sounds_.Hear(renderer_, terrain, land_, ears, eye, renderer_.shown_sky());
  } else {
    sounds_.HearLogin(renderer_, terrain, land_, ears);
  }
  if (!glass_.idle()) {
    const world::Terminal& own = own_land_.terminals(glass_.terminal());
    sounds_.Hum(glass_.lit(), std::hypot(own.x() - ears.x, own.z() - ears.z));
  }
  return true;
}

void App::DrawCinematic() {
  switch (
      cinema_screen_.Build(cinema_.reel(), window_.step(), now_.layout.touch)) {
    case CinemaScreen::Choice::kNext:
      cinema_.Next();
      break;
    case CinemaScreen::Choice::kSkip:
      cinema_.Skip();
      break;
    case CinemaScreen::Choice::kNothing:
      break;
  }
}

}  // namespace nanommo
