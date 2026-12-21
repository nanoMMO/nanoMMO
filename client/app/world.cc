// The world's part of a frame: the keys sent once each of the server's ticks,
// the land built behind the loading screen, everyone placed and drawn where
// we see them, and what the player clicks on in the world.

#include "common/content/world.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/app/app.h"
#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/render/picking.h"
#include "client/scenery/gate.h"
#include "client/ui/chat_window.h"
#include "client/ui/map.h"
#include "client/ui/quest_window.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "server/world/inventory.h"

namespace nanommo {
namespace {

// The server's tick, 20 a second, which the keys go out at.
constexpr float kInputTick = 0.05f;

Pace PaceOf(const protocol::Player& player, const ItemTable& items) {
  for (const uint32_t id : player.wearing()) {
    const auto item = items.by_id.find(id);
    if (item != items.by_id.end() && item->second.has_mount()) {
      return {.walk = item->second.mount().walk(),
              .run = item->second.mount().run()};
    }
  }
  return {};
}

// In metres from where we walk to by ourselves: there.
constexpr float kThere = 0.6f;

// In seconds: a walk we asked for that stands still after this has ended, as
// we got there, or something stopped us.
constexpr float kSetOff = 0.5f;

// The player we're duelling, or 0.
uint32_t Opponent(const protocol::Duel& duel) {
  return duel.state() == protocol::DUEL_FIGHTING ? duel.opponent_id() : 0;
}

}  // namespace

void App::Restart() {
  sent_.Clear();
  LetGo();
  nearby_ = 0;
  // So that the land is built again, behind the loading screen.
  terrain_.reset();
}

void App::LetGo() {
  target_ = 0;
  target_player_ = 0;
}

void App::SendKeys(Link& connection) {
  const Vector3 direction = camera_.Relative(Movement());
  const bool run = Running();
  // Space swings at what's picked, and stays unused while there's no target,
  // as a skill on the bar does.
  const bool attack = Attacking() && (target_ != 0 || target_player_ != 0);
  sent_.set_x(direction.x);
  sent_.set_z(direction.z);
  sent_.set_run(run);
  sent_.set_attack(attack);
  sent_.set_target(target_);
  sent_.set_target_player(target_player_);
  // The keys go once each of the server's ticks, numbered, so that it applies
  // them in order, a tick each, and says which it's applied. A slow frame
  // sends three at most, as many as the server lets wait.
  input_clock_ = std::min(input_clock_ + GetFrameTime(), kInputTick * 3);
  while (input_clock_ >= kInputTick) {
    input_clock_ -= kInputTick;
    protocol::Input numbered = sent_;
    numbered.set_sequence(++sequence_);
    numbered.set_seen(connection.whole());
    numbered.set_drawn(interpolation_.Drawn(GetTime()));
    connection.Send(numbered);
    round_trip_.Sent(sequence_, GetTime());
    // And they walk us now, as the server will when they reach it, unless
    // it's steering us itself, when they don't.
    if (terrain_) {
      const bool steered = connection.world().steered();
      prediction_.Walk(*terrain_, sequence_, steered ? 0.0f : direction.x,
                       steered ? 0.0f : direction.z, run, kInputTick);
    }
  }
  keys_ = direction;
  keys_run_ = run;
  round_trip_.Acked(connection.world().acked(), GetTime());
  // The keys and a swing call off a walk we asked for, as on the server.
  if (direction.x != 0.0f || direction.z != 0.0f || attack) {
    destination_.reset();
  }
}

void App::Arrive(Link& connection) {
  const protocol::World& world = connection.world();
  if (world.players_size() != nearby_) {
    nearby_ = world.players_size();
    std::cout << "nanommo client: we're player " << world.you() << ", "
              << nearby_ << " nearby" << '\n';
  }
  // Each land has a seed of its own, so a new seed is a new land. Until our
  // world comes, we don't know which land we're in.
  const bool arrived = world.you() != 0;
  const bool new_land =
      arrived && (!terrain_ || terrain_->seed() != world.seed());
  // Building a land holds up the frame, so it's built behind the loading
  // screen, once that's on the screen.
  if (new_land && loading_.covered()) {
    // A land this client doesn't know, from a newer server, looks like the
    // Meadows.
    land_ = world.land() < Lands().size() ? static_cast<int>(world.land()) : 0;
    terrain_.emplace(world.seed(), ShapeOf(content_.world, land_));
    renderer_.set_terrain(*terrain_, land_);
    renderer_.set_cubes(GateCubes(*terrain_, land_));
    // The map is the world as it looks from above, drawn once here.
    windows_.land_map.Build(
        *terrain_, land_,
        renderer_.Overhead(static_cast<int>(2.0f * terrain_->half_size()) *
                           LandMap::kPixelsPerMetre));
    std::cout << "nanommo client: in the " << Lands()[land_].name << '\n';
    arrival_due_ = true;
    // What we picked, and where we walked to, were the last land's.
    LetGo();
    destination_.reset();
    loading_.Lift();
  } else if (!arrived || new_land || session_.moving()) {
    loading_.Cover();
  } else if (loading_.covering()) {
    loading_.Lift();
  }
  now_.in_world = arrived && terrain_ && terrain_->seed() == world.seed();
}

void App::UpdateWorld(Link& connection, const Terrain& terrain) {
  const protocol::World& world = connection.world();
  const bool lobbied = Lands()[land_].battle && world.battle().lobby() > 0;
  if (lobbied != lobby_.has_value()) {
    if (lobbied) {
      lobby_.emplace(content_.campus, terrain);
    } else {
      lobby_.reset();
    }
    prediction_.set_built(lobby_ ? lobby_->built() : Built{});
  }
  // A world's parts fill in its snapshot, whichever frame each comes in.
  interpolation_.Add(world, GetTime());
  // Each world from the server puts us where it has us, after the keys it
  // applied, and walks us again through those it hasn't yet.
  if (world.sent() != corrected_at_) {
    corrected_at_ = world.sent();
    for (const protocol::Player& player : world.players()) {
      if (player.id() == world.you()) {
        prediction_.set_pace(PaceOf(player, content_.items));
        prediction_.Correct(terrain, PositionOf(player), world.acked(),
                            kInputTick);
      }
    }
  }
  prediction_.Settle(GetFrameTime());
  // The camera follows us, which would make the world jump with each tick if
  // we were drawn where the last one left us.
  const bool steered = world.steered();
  prediction_.Lead(terrain, steered ? 0.0f : keys_.x, steered ? 0.0f : keys_.z,
                   keys_run_, input_clock_);
  std::vector<Figure> figures =
      animator_.Update(Predicted(interpolation_.Shown(world, GetTime()),
                                 prediction_, keys_.x, keys_.z, keys_run_),
                       GetFrameTime());
  // Ourselves where the prediction has us, as the interpolation draws the
  // others a moment ago.
  for (Figure& figure : figures) {
    if (figure.you && prediction_.placed()) {
      figure.position.x = prediction_.shown_x();
      figure.position.z = prediction_.shown_z();
    }
  }
  for (Figure& figure : figures) {
    figure.position.y =
        lobby_ && lobby_->Inside(figure.position.x, figure.position.z)
            ? lobby_->floor()
            : terrain.Height(figure.position.x, figure.position.z);
  }
  const auto you = std::ranges::find_if(figures, &Figure::you);
  now_.dead = you != figures.end() && you->to == protocol::MOTION_DEAD;
  if (you != figures.end() && Lands()[land_].battle) {
    now_.rival_of = you->faction;
  }
  if (you != figures.end()) {
    camera_.Update(you->position, CameraTurn(GetFrameTime()), CameraTilt(),
                   CameraZoom(), terrain, GetFrameTime());
    renderer_.set_camera(camera_.camera());
  }
  now_.here = you != figures.end() ? you->position : Vector3{0.0f, 0.0f, 0.0f};
  if (destination_) {
    walking_for_ += GetFrameTime();
    const bool there = std::hypot(now_.here.x - destination_->x,
                                  now_.here.z - destination_->z) < kThere;
    const bool stopped = walking_for_ > kSetOff && you != figures.end() &&
                         you->to == protocol::MOTION_IDLE;
    if (there || stopped || now_.dead) {
      destination_.reset();
    }
  }
  for (const protocol::Event& event : connection.TakeEvents()) {
    combat_text_.Add(event, world.you());
    // A blow that takes a tenth of our health or more jolts the frame, the
    // harder the more it takes.
    if (event.kind() == protocol::EVENT_HURT && event.player() == world.you() &&
        you != figures.end() && you->max_health > 0) {
      const float share = static_cast<float>(event.amount()) /
                          static_cast<float>(you->max_health);
      if (share >= 0.1f) {
        renderer_.Jolt(std::min(0.5f + 2.0f * (share - 0.1f), 1.0f));
      }
    }
    if (event.kind() == protocol::EVENT_HIT) {
      renderer_.Struck(event.monster(), event.player());
    }
  }
  combat_text_.Update(GetFrameTime());
  // A line that links an item, or marks a place, names it in brackets, as
  // the chat shows it.
  bubbles_.Hear(connection.chat(), [this](const protocol::Chat& line) {
    std::string text =
        line.has_item() ? LinkedText(line.text(), line.item(), content_.items)
                        : line.text();
    return line.has_mark() ? MarkedText(text, line.mark()) : text;
  });
  bubbles_.Update(GetFrameTime());
  MarkQuestGivers(figures, content_, connection.quests());
  // The monster we picked, while it's alive and near enough to be sent.
  if (std::ranges::none_of(figures, [this](const Figure& f) {
        return f.monster && f.id == target_ && f.to != protocol::MOTION_DEAD;
      })) {
    target_ = 0;
  }
  // And the player, while we're duelling them, or they're alive in the guild
  // at war with ours, or a rival in Campus Martius.
  const std::string& enemy = connection.guild().war().enemy();
  if (target_player_ != Opponent(connection.duel()) &&
      std::ranges::none_of(figures, [&](const Figure& f) {
        return f.id == target_player_ && Enemy(f, enemy, now_.rival_of) &&
               f.to != protocol::MOTION_DEAD;
      })) {
    target_player_ = 0;
  }
  renderer_.set_figures(std::move(figures));
  // Campus Martius has no gates, and its standards change colour as they're
  // taken, so they're built again from the world each frame.
  if (lobby_) {
    renderer_.set_cubes(lobby_->cubes());
  } else if (Lands()[land_].battle) {
    now_.standards =
        Banners(content_.campus, world.battle(), content_.factions);
    renderer_.set_cubes(StandardCubes(terrain, now_.standards));
  }
  renderer_.set_ground(GroundCubes(world, content_.items, terrain));
  // The sky the server sent, as much of it as the player wants.
  renderer_.set_sky(world.sky(), {.day_night = settings_.graphics.day_night,
                                  .weather = settings_.graphics.weather});
  renderer_.Animate(GetFrameTime());
  sounds_.Hear(renderer_, terrain, land_, now_.here, camera_.camera(),
               renderer_.shown_sky(), settings_.graphics);
}

void App::Click(Link& connection, const Terrain& terrain) {
  // A click on an NPC opens their window, on a monster or a foe (a duel, a war
  // or Campus Martius) picks it, and on neither drops the pick. The cursor
  // shows which, and a tap is the click on touch.
  const std::optional<Vector2> pointer = PointerPosition();
  if (!pointer || now_.dead) {
    return;
  }
  const protocol::World& world = connection.world();
  const Ray ray = GetScreenToWorldRay(*pointer, camera_.camera());
  const Figure* npc = PickNpc(renderer_.figures(), ray, now_.here);
  const Figure* monster =
      npc == nullptr
          ? PickMonster(renderer_.figures(), ray, Opponent(connection.duel()),
                        connection.guild().war().enemy(), now_.rival_of)
          : nullptr;
  const std::optional<std::size_t> item =
      npc == nullptr && monster == nullptr
          ? PickCube(renderer_.ground(), ray, now_.here)
          : std::nullopt;
  if (npc != nullptr) {
    now_.pointing = Pointing::kNpc;
  } else if (monster != nullptr) {
    now_.pointing = Pointing::kMonster;
  } else if (item) {
    now_.pointing = Pointing::kItem;
    now_.pointed_item = world.ground(static_cast<int>(*item));
  }
  if (const Figure* anyone = PickAnyone(renderer_.figures(), ray)) {
    now_.pointed = Who(*anyone);
  }
  if (ClickedWorld()) {
    const std::optional<Vector3> water =
        npc == nullptr && monster == nullptr && !now_.pointed_item &&
                RodReach(content_.items, connection.inventory()) > 0.0f
            ? PickWater(terrain, ray)
            : std::nullopt;
    const bool fishing = std::ranges::any_of(
        world.players(), [&world](const protocol::Player& p) {
          return p.id() == world.you() && p.has_fishing();
        });
    if (now_.pointed_item) {
      now_.pick_up = now_.pointed_item->id();
    } else if (water) {
      protocol::Input fish = sent_;
      if (fishing) {
        fish.mutable_fish()->set_reel(true);
      } else {
        *fish.mutable_fish()->mutable_cast() =
            ToProtocol({.x = water->x, .z = water->z});
      }
      connection.Send(fish);
    } else if (npc == nullptr) {
      // A tap on the ground walks there, so on a touch screen it keeps what's
      // picked.
      if (monster != nullptr || !TouchScreen()) {
        const bool player = monster != nullptr && !monster->monster;
        target_ = monster != nullptr && !player ? monster->id : 0;
        target_player_ = player ? monster->id : 0;
      }
    } else {
      windows_.Open(*npc);
    }
  }
  // A double click on the ground, or a tap, walks there, around what's in the
  // way.
  if (npc == nullptr && monster == nullptr && !now_.pointed_item &&
      WalkHere()) {
    if (const std::optional<Vector3> ground = PickGround(terrain, ray);
        ground && terrain.Walkable(ground->x, ground->z)) {
      WalkTo(connection, terrain, ground->x, ground->z);
    }
  }
}

void App::WalkTo(Link& connection, const Terrain& terrain, float x, float z) {
  // Asks the world to walk us there, around what's in the way.
  protocol::Input walk = sent_;
  *walk.mutable_walk_to() = ToProtocol({.x = x, .z = z});
  connection.Send(walk);
  destination_ = Vector3{x, terrain.Height(x, z), z};
  walking_for_ = 0.0f;
}

void App::Show(Link& connection, const Terrain& terrain) {
  renderer_.set_target(target_, target_player_);
  renderer_.set_destination(destination_);
  // A duel's flag, from its countdown on.
  std::optional<Vector3> flag;
  if (const protocol::Duel& duel = connection.duel(); duel.has_flag()) {
    const float x = Metres(duel.flag().x_cm());
    const float z = Metres(duel.flag().z_cm());
    flag = Vector3{x, terrain.Height(x, z), z};
  }
  renderer_.set_flag(flag);
  // The monsters' skills on their way, each where it was aimed.
  telegraphs_.Update(connection.world(), GetFrameTime(), now_.rival_of);
  renderer_.set_telegraphs(telegraphs_.shown());
}

}  // namespace nanommo
