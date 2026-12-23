#include "tools/sounds/stage.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "common/content/rig.h"
#include "common/content/skills.h"
#include "server/world/walking.h"

namespace nanommo::sounds {

namespace {

using Act = Stage::Act;

float Seconds(uint32_t ms) { return static_cast<float>(ms) / 1000.0f; }

float PaceOf(const skills::Skill& skill) {
  return skill.effect().pace() > 0.0f ? skill.effect().pace() : 1.0f;
}

float LengthOf(const Content& content, uint32_t skill, uint32_t weapon) {
  const skills::Skill& cast = content.skills.by_id.at(skill);
  return cast.effect().weapon()
             ? PaceOf(cast) *
                   Seconds(content.items.by_id.at(weapon).weapon().swing_ms())
             : Seconds(cast.effect().cast_ms());
}

const items::Weapon* WeaponOf(const Content& content, uint32_t item) {
  const auto found = content.items.by_id.find(item);
  return found != content.items.by_id.end() && found->second.has_weapon()
             ? &found->second.weapon()
             : nullptr;
}

}  // namespace

Stage::Stage(const Content& content, std::vector<Actor> actors)
    : content_(content), actors_(std::move(actors)) {}

float Stage::SpeedOf(const Actor& actor, bool run) const {
  if (!actor.monster) {
    return run ? kRunSpeed : kWalkSpeed;
  }
  const monsters::Fight& fight = content_.monsters.kinds.at(actor.kind).fight();
  const float speed = run ? fight.run_speed() : fight.walk_speed();
  return speed > 0.0f ? speed : (run ? kRunSpeed : kWalkSpeed);
}

std::vector<Figure> Stage::At(float seconds) const {
  std::vector<Figure> figures;
  for (const Actor& actor : actors_) {
    Figure figure = {.id = actor.id,
                     .you = actor.you,
                     .monster = actor.monster,
                     .kind = actor.kind};
    figure.weapon = actor.weapon;
    figure.position = {actor.x, 0.0f, actor.z};
    figure.health = figure.max_health = 100;
    if (actor.monster) {
      const monsters::Kind& kind = content_.monsters.kinds.at(actor.kind);
      figure.swing = Seconds(kind.fight().swing_ms());
      figure.hit = Seconds(kind.fight().hit_ms());
      figure.height = kind.look().height();
    }
    figure.to_time = seconds;
    for (const Act& act : actor.acts) {
      if (act.from > seconds) {
        break;
      }
      const float since = seconds - act.from;
      figure.target = 0;
      figure.to_skill = 0;
      figure.to_time = since;
      switch (act.kind) {
        case Act::Kind::kStand:
          figure.to = protocol::MOTION_IDLE;
          break;
        case Act::Kind::kGo: {
          // Lasts until the next act, which must leave enough time.
          const float dx = act.x - figure.position.x;
          const float dz = act.z - figure.position.z;
          const float away = std::hypot(dx, dz);
          const float gone = std::min(since * SpeedOf(actor, act.run), away);
          if (away > 0.0f) {
            figure.position.x += dx * gone / away;
            figure.position.z += dz * gone / away;
          }
          figure.to = gone >= away ? protocol::MOTION_IDLE
                      : act.run    ? protocol::MOTION_RUN
                                   : protocol::MOTION_WALK;
          break;
        }
        case Act::Kind::kCast:
          ++figure.casts;
          figure.target = act.target;
          for (const Actor& other : actors_) {
            if (other.monster && other.id == act.target) {
              figure.yaw = std::atan2(other.x - figure.position.x,
                                      other.z - figure.position.z);
            }
          }
          if (since <= LengthOf(content_, act.skill, actor.weapon)) {
            figure.to = protocol::MOTION_SKILL;
            figure.to_skill = act.skill;
          } else {
            figure.to = protocol::MOTION_IDLE;
          }
          break;
        case Act::Kind::kSwing:
          figure.to = protocol::MOTION_ATTACK;
          break;
        case Act::Kind::kDie:
          figure.to = protocol::MOTION_DEAD;
          figure.health = 0;
          break;
      }
    }
    figures.push_back(figure);
  }
  return figures;
}

std::vector<Contact> Stage::Contacts(float from, float to,
                                     const std::vector<Figure>& figures) const {
  std::vector<Contact> contacts;
  for (const Actor& actor : actors_) {
    const items::Weapon* weapon = WeaponOf(content_, actor.weapon);
    for (const Act& act : actor.acts) {
      if (act.kind != Act::Kind::kCast) {
        continue;
      }
      const skills::Skill& skill = content_.skills.by_id.at(act.skill);
      const std::vector<Beat> beats = BeatsOf(skill, weapon);
      for (std::size_t beat = 0; beat < beats.size(); ++beat) {
        const float at = act.from + beats[beat].at;
        if (at <= from || at > to) {
          continue;
        }
        const auto attacker =
            std::ranges::find_if(figures, [&](const Figure& figure) {
              return !figure.monster && figure.id == actor.id;
            });
        contacts.push_back(
            {.player = actor.id,
             .skill = act.skill,
             .weapon = actor.weapon,
             .beat = static_cast<int>(beat),
             .beats = static_cast<int>(beats.size()),
             .struck = StruckBy(skill, weapon, *attacker, figures)});
      }
    }
  }
  return contacts;
}

std::optional<Gait> Stage::GaitOf(const Figure& figure) const {
  if (figure.to != protocol::MOTION_WALK && figure.to != protocol::MOTION_RUN) {
    return std::nullopt;
  }
  const bool run = figure.to == protocol::MOTION_RUN;
  const rig::Rig* rig = &content_.rig;
  float moves = 0.0f;
  float scale = 1.0f;
  if (figure.monster) {
    const monsters::Kind& kind = content_.monsters.kinds.at(figure.kind);
    const auto body = content_.monsters.bodies.find(kind.look().body());
    const auto found = body != content_.monsters.bodies.end()
                           ? content_.monsters.rigs.find(body->second.rig())
                           : content_.monsters.rigs.end();
    if (found != content_.monsters.rigs.end()) {
      rig = &found->second;
    }
    moves = run ? kind.fight().run_speed() : kind.fight().walk_speed();
    scale = kind.look().height() / HeightOf(*rig);
  }
  const rig::Gait& gait = run ? rig->run() : rig->walk();
  if (gait.speed() > 0.0f && moves > 0.0f) {
    scale *= gait.speed() / moves;
  }
  return Gait{.loops = figure.to_time / (Seconds(gait.cycle_ms()) * scale)};
}

Stereo Render(const Content& content, const Stage& stage, Ground ground,
              float seconds) {
  Soundboard board(content, Takes::On::kThread);
  const auto length = static_cast<std::size_t>(SamplesIn(seconds));
  Stereo mix = {.left = Samples(length), .right = Samples(length)};
  std::size_t done = 0;
  for (int frame = 1; done < length; ++frame) {
    const float now = static_cast<float>(frame) * Stage::kStep;
    const float before = now - Stage::kStep;
    const std::vector<Figure> figures = stage.At(now);
    const auto you = std::ranges::find_if(figures, &Figure::you);
    board.Hear(
        {.figures = figures,
         .contacts = stage.Contacts(before, now, figures),
         .gait = [&](const Figure& f) { return stage.GaitOf(f); },
         .ground = [&](const Figure&) { return ground; },
         .ears = you->position,
         .space = ground == Ground::kStone ? Space::kHall : Space::kOpen},
        Stage::kStep);
    // Waits for the worker, which runs between frames in the game.
    board.takes().Finish();
    const std::size_t until =
        std::min(static_cast<std::size_t>(SamplesIn(now)), length);
    board.mixer().Fill(std::span(mix.left).subspan(done, until - done),
                       std::span(mix.right).subspan(done, until - done));
    done = until;
  }
  return mix;
}

std::vector<Stage::Actor> MeadowsFight(const Content& content) {
  constexpr uint32_t kHorse = 25;
  constexpr uint32_t kBoar = 15;
  constexpr uint32_t kFirst = 1;
  constexpr uint32_t kSecond = 2;
  constexpr uint32_t kThird = 3;
  constexpr uint32_t kSword = 1;
  constexpr uint32_t kGreatsword = 23;
  constexpr uint32_t kSpear = 24;
  constexpr uint32_t kAxe = 25;
  constexpr uint32_t kHammer = 26;
  const auto named = [&](std::string_view name) {
    for (const auto& [id, skill] : content.skills.by_id) {
      if (skill.name() == name) {
        return id;
      }
    }
    return content.skills.attack;
  };
  const auto stand = [](float from) { return Act{.from = from}; };
  const auto go = [](float from, float x, float z) {
    return Act{.from = from, .kind = Act::Kind::kGo, .x = x, .z = z};
  };
  const auto die = [](float from) {
    return Act{.from = from, .kind = Act::Kind::kDie};
  };
  const auto swing = [](float from) {
    return Act{.from = from, .kind = Act::Kind::kSwing};
  };
  const auto cast = [](float from, uint32_t skill, uint32_t target) {
    return Act{.from = from,
               .kind = Act::Kind::kCast,
               .skill = skill,
               .target = target};
  };
  // Repeats the basic attack combo.
  const auto fight = [&](Stage::Actor& actor, float from, float until,
                         uint32_t target) {
    uint32_t skill = content.skills.attack;
    while (from < until) {
      actor.acts.push_back(cast(from, skill, target));
      from += LengthOf(content, skill, actor.weapon);
      skill = content.skills.by_id.at(skill).next();
      if (skill == 0) {
        skill = content.skills.attack;
      }
    }
    actor.acts.push_back(stand(from));
    return from;
  };
  Stage::Actor you = {.id = 1, .you = true, .weapon = kSword};
  you.acts.push_back(go(0.0f, 0.0f, -5.4f));
  float at = fight(you, 1.9f, 9.0f, kFirst);
  you.acts.back() = cast(at, named("Phantom Rush"), kFirst);
  at += 1.5f;
  you.acts.push_back(go(at, -4.4f, -5.0f));
  at = fight(you, at + 1.5f, at + 5.0f, kSecond);
  // The last hit kills the second horse.
  const float felled = at - 0.99f;
  you.acts.back() = go(at, 0.2f, -5.6f);
  you.acts.push_back(cast(at + 1.5f, named("Whirlwind"), kFirst));
  const float whirled = at + 1.5f + 0.99f;

  Stage::Actor second = {.id = 2, .weapon = kGreatsword, .x = 2.6f, .z = -7.4f};
  fight(second, 0.2f, 18.0f, kFirst);
  Stage::Actor third = {.id = 3, .weapon = kSpear, .x = -8.2f, .z = -5.6f};
  fight(third, 0.7f, 14.5f, kSecond);
  Stage::Actor fourth = {.id = 4, .weapon = kAxe, .x = 6.6f, .z = -4.4f};
  fight(fourth, 0.4f, 7.6f, kThird);
  fourth.acts.back() = go(10.2f, 1.8f, -8.6f);
  fight(fourth, 12.4f, 17.6f, kFirst);
  Stage::Actor fifth = {.id = 5, .weapon = kHammer, .x = -6.4f, .z = -7.2f};
  fight(fifth, 1.0f, 14.0f, kSecond);
  Stage::Actor sixth = {.id = 6, .weapon = kSword, .x = 5.2f, .z = -2.4f};
  fight(sixth, 0.0f, 8.0f, kThird);
  sixth.acts.back() = go(10.0f, -0.8f, -8.8f);
  fight(sixth, 12.6f, 17.4f, kFirst);

  Stage::Actor horse = {
      .id = kFirst, .monster = true, .kind = kHorse, .x = 0.8f, .z = -7.0f};
  horse.acts = {swing(0.3f), swing(3.9f), swing(13.5f), die(whirled)};
  Stage::Actor mare = {
      .id = kSecond, .monster = true, .kind = kHorse, .x = -6.0f, .z = -5.2f};
  mare.acts = {swing(1.1f), swing(13.1f), die(felled)};
  Stage::Actor boar = {
      .id = kThird, .monster = true, .kind = kBoar, .x = 5.0f, .z = -4.0f};
  boar.acts = {swing(0.6f), die(9.4f)};
  return {you, second, third, fourth, fifth, sixth, horse, mare, boar};
}

}  // namespace nanommo::sounds
