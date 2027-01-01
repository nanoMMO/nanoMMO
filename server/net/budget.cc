#include "server/net/budget.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "tracy/Tracy.hpp"

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

namespace {

enum class Goes { kHeld, kMoved, kWhole };

struct Owed {
  Remembered::Unit* known = nullptr;
  const Serialized* unit = nullptr;
  /// Serialized size of the parts to send, or kMovedSize for a position update.
  std::size_t size = 0;
  bool name = false;
  /// rest if the unit needs a whole piece, place if a position update would do.
  bool rest = false;
  bool place = false;
  Goes goes = Goes::kHeld;
};

// Sent regardless of the budget: the player, targets, attackers and monsters
// whose skill can reach the player.
bool InTheFight(uint32_t you, const Player& player, const Serialized& unit,
                float distance) {
  if (unit.kind == Piece::Kind::kMonster) {
    return unit.id == player.target || unit.after == you ||
           (unit.reach > 0.0f && distance <= unit.reach);
  }
  return unit.id == you || unit.id == player.target_player || unit.after == you;
}

// Positions get at least 3/4 of the room, whole pieces what remains. The last
// piece may exceed the budget, or a large one would starve.
void Fit(std::vector<Owed>& owed, std::size_t budget, std::size_t spent) {
  std::vector<std::pair<float, Owed*>> places;
  std::vector<std::pair<float, Owed*>> wholes;
  places.reserve(owed.size());
  wholes.reserve(owed.size());
  std::size_t owing = 0;
  for (Owed& each : owed) {
    if (each.goes != Goes::kHeld) {
      continue;
    }
    if (each.place) {
      places.emplace_back(each.known->place_priority, &each);
    }
    if (each.rest) {
      wholes.emplace_back(each.known->priority, &each);
      owing += each.size;
    }
  }
  const std::size_t left = budget - std::min(budget, spent);
  const std::size_t room =
      (left - std::min(left / 4, owing) + kMovedSize - 1) / kMovedSize;
  if (room < places.size()) {
    std::ranges::nth_element(
        places, places.begin() + static_cast<std::ptrdiff_t>(room),
        std::ranges::greater(), &std::pair<float, Owed*>::first);
    places.resize(room);
  }
  for (const auto& [priority, each] : places) {
    each->goes = Goes::kMoved;
    spent += kMovedSize;
  }
  // A heap, since a crowd has hundreds and about twenty of them fit.
  std::ranges::make_heap(wholes, std::ranges::less(),
                         &std::pair<float, Owed*>::first);
  while (!wholes.empty() && spent < budget) {
    std::ranges::pop_heap(wholes, std::ranges::less(),
                          &std::pair<float, Owed*>::first);
    Owed* const each = wholes.back().second;
    wholes.pop_back();
    spent += each->size - (each->goes == Goes::kMoved ? kMovedSize : 0);
    each->goes = Goes::kWhole;
  }
}

// The lists of still, held, gone and moved units, split to fit in datagrams.
class Lists {
 public:
  explicit Lists(Origin origin) : origin_(origin) {}

  void AddStill(uint64_t key) { AddId(key >= kMonsterKeys ? 1 : 0, key); }
  void AddHeld(uint64_t key) { AddId(key >= kMonsterKeys ? 3 : 2, key); }
  void AddGone(uint64_t key) { AddId(key >= kMonsterKeys ? 5 : 4, key); }

  void AddMoved(const Serialized& unit) {
    List& list = moved_[unit.kind == Piece::Kind::kMonster ? 1 : 0];
    nanommo::AddMoved(
        list.numbers, list.before, unit.id,
        {.x_cm = unit.at.x.centimetres(), .z_cm = unit.at.z.centimetres()},
        unit.gait, origin_);
    list.before = unit.id;
    if (++list.size == kMostMoved) {
      Take(list);
    }
  }

  std::vector<std::string> Bytes() && {
    for (List& list : ids_) {
      Take(list);
    }
    for (List& list : moved_) {
      Take(list);
    }
    return std::move(bytes_);
  }

 private:
  struct List {
    explicit List(int field) : numbers(static_cast<uint32_t>(field)) {}

    Packed numbers;
    int size = 0;
    uint32_t before = 0;
  };

  void AddId(std::size_t list, uint64_t key) {
    ids_[list].numbers.Add(static_cast<uint32_t>(key % kMonsterKeys));
    if (++ids_[list].size == kMostIds) {
      Take(ids_[list]);
    }
  }

  void Take(List& list) {
    if (list.size > 0) {
      bytes_.push_back(list.numbers.Take());
      list.size = 0;
      list.before = 0;
    }
  }

  Origin origin_;
  std::array<List, 6> ids_ = {List(protocol::World::kStillPlayersFieldNumber),
                              List(protocol::World::kStillMonstersFieldNumber),
                              List(protocol::World::kHeldPlayersFieldNumber),
                              List(protocol::World::kHeldMonstersFieldNumber),
                              List(protocol::World::kGonePlayersFieldNumber),
                              List(protocol::World::kGoneMonstersFieldNumber)};
  std::array<List, 2> moved_ = {
      List(protocol::World::kMovedPlayersFieldNumber),
      List(protocol::World::kMovedMonstersFieldNumber)};
  std::vector<std::string> bytes_;
};

}  // namespace

float Growth(float distance) {
  return 10000.0f / std::max(distance * 1000.0f, 100.0f);
}

Chosen Choose(Remembered& remembered, std::span<const Serialized* const> units,
              uint32_t you, const Player& player, Origin origin,
              std::size_t budget, bool changes, Tally& tally) {
  Chosen chosen{.changes = changes && remembered.has_world()};
  Lists lists(origin);
  std::vector<Owed> owed;
  owed.reserve(units.size());
  std::size_t spent = 0;
  std::size_t owing = 0;
  for (const Serialized* unit : units) {
    Remembered::Unit& known = remembered.Note(unit->key(), unit->hashes);
    const float dx = unit->at.x - player.x;
    const float dz = unit->at.z - player.z;
    const float distance = std::sqrt(dx * dx + dz * dz);
    const bool fight = InTheFight(you, player, *unit, distance);
    // Wait for the ack of a part in flight, except in combat. Positions are
    // small and repeat until acked.
    const auto lacks = [&](const Remembered::Part& part) {
      return !part.has && (fight || !changes || !remembered.OnItsWay(part));
    };
    const bool name = lacks(known.name);
    const bool rest = name || lacks(known.rest);
    const bool moved = !known.place.has;
    const bool own = unit->kind == Piece::Kind::kPlayer && unit->id == you;
    // The player's part of the snapshot carries the player's combat state.
    if (own ? !name : !rest && !moved) {
      ++tally.still;
      if (!chosen.changes && !own) {
        lists.AddStill(unit->key());
      }
      continue;
    }
    const bool whole = rest || !changes;
    Owed each{.known = &known,
              .unit = unit,
              .size = whole ? SizeOf(unit->Whole(name), origin) : kMovedSize,
              .name = name,
              .rest = whole,
              .place = changes && moved && known.went};
    if (fight) {
      each.goes = each.rest ? Goes::kWhole : Goes::kMoved;
      spent += each.size;
    } else {
      owing += each.size;
      known.priority += each.rest ? Growth(distance) : 0.0f;
      known.place_priority += each.place ? Growth(distance) : 0.0f;
    }
    owed.push_back(each);
  }
  if (spent + owing <= budget) {
    for (Owed& each : owed) {
      each.goes = each.rest ? Goes::kWhole : Goes::kMoved;
    }
  } else {
    ZoneScopedN("budget");
    Fit(owed, budget, spent);
  }

  for (const Owed& each : owed) {
    Remembered::Unit& known = *each.known;
    switch (each.goes) {
      case Goes::kWhole:
        ++tally.whole;
        known.went = true;
        known.priority = known.place_priority = 0.0f;
        Remembered::Send(known.rest);
        Remembered::Send(known.place);
        if (each.name) {
          Remembered::Send(known.name);
        }
        chosen.pieces.push_back(each.unit->Whole(each.name));
        break;
      case Goes::kMoved:
        ++tally.moved;
        known.place_priority = 0.0f;
        Remembered::Send(known.place);
        lists.AddMoved(*each.unit);
        break;
      case Goes::kHeld: {
        const bool as_it_is = known.place.has && known.rest.has;
        ++(as_it_is ? tally.still : tally.held);
        if (as_it_is && !chosen.changes) {
          lists.AddStill(each.unit->key());
        } else if (known.went && (!chosen.changes || !known.place.has)) {
          // A unit never sent would be matched to one of another copy.
          lists.AddHeld(each.unit->key());
        }
        break;
      }
    }
  }
  for (const uint64_t key : remembered.Gone()) {
    if (chosen.changes) {
      lists.AddGone(key);
    }
  }
  chosen.lists = std::move(lists).Bytes();
  std::vector<Piece> pieces;
  pieces.reserve(chosen.lists.size() + chosen.pieces.size());
  for (const std::string& list : chosen.lists) {
    pieces.push_back({.bytes = list});
  }
  pieces.insert(pieces.end(), chosen.pieces.begin(), chosen.pieces.end());
  chosen.pieces = std::move(pieces);
  return chosen;
}

}  // namespace nanommo
