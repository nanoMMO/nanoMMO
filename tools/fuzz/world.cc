#include "server/world/world.h"

#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>

#include <fuzzer/FuzzedDataProvider.h>
#include "absl/base/no_destructor.h"
#include "absl/log/absl_check.h"

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"
#include "server/world/walking.h"

// A client can send any input, so the fuzzer plays with any input, and checks
// what the world has to keep true.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, std::size_t size) {
  // Held without a destructor, as the guide asks of statics, since they're
  // used until the process exits.
  static const absl::NoDestructor<std::shared_ptr<const nanommo::Content>>
      loaded(std::make_shared<const nanommo::Content>(
          *nanommo::ReadContent(NANOMMO_CONTENT_FOLDER)));
  const std::shared_ptr<const nanommo::Content>& content = *loaded;
  // Making the island takes a while, so each input plays in a world of the
  // same one, made once with its paths. A world can't be copied, as Campus
  // Martius's field's entities can't.
  static const nanommo::Terrain* const island =
      new nanommo::Terrain(1, nanommo::PlainShape(content->world));
  static const absl::NoDestructor<std::shared_ptr<nanommo::Paths>> found(
      std::make_shared<nanommo::Paths>(*island));
  const std::shared_ptr<nanommo::Paths>& paths = *found;
  FuzzedDataProvider input(data, size);
  // Any 32 bits make a float, NaNs and infinities too, as a client could send.
  const auto any_float = [&input] {
    return std::bit_cast<float>(input.ConsumeIntegral<uint32_t>());
  };
  // A place in the bag or worn, past the ends and in slots that aren't
  // slots too, as a client could send.
  const auto any_place = [&input] {
    return input.ConsumeBool()
               ? nanommo::InBag(input.ConsumeIntegralInRange<uint32_t>(0, 30))
               : nanommo::Worn(static_cast<nanommo::items::Slot>(
                     input.ConsumeIntegralInRange(0, 8)));
  };
  nanommo::World world(1, *island, content, paths);
  nanommo::SpawnMonsters(world, 0, content->monsters);
  nanommo::SpawnNpcs(world, 0, content->npcs);
  while (input.remaining_bytes() > 0) {
    const uint32_t id = input.ConsumeIntegralInRange<uint32_t>(1, 3);
    const bool playing = world.players().contains(id);
    switch (input.ConsumeIntegralInRange(0, 13)) {
      case 0:
        // Up to level four, where the last skill is.
        if (!playing) {
          world.Join(id,
                     {.name = "bot",
                      .experience = input.ConsumeIntegralInRange(0u, 999u)});
        }
        break;
      case 1:
        world.SetInput(id, any_float(), any_float(), input.ConsumeBool(),
                       input.ConsumeBool());
        break;
      case 2:
        world.Step(std::chrono::milliseconds(50));
        break;
      case 3:
        world.UseSkill(id, input.ConsumeIntegralInRange<uint32_t>(0, 5));
        break;
      case 4:
        world
            .Learn(id, input.ConsumeIntegralInRange<uint32_t>(0, 9),
                   input.ConsumeIntegralInRange<uint32_t>(0, 5))
            .IgnoreError();
        break;
      case 5:
        // Beside a move of an item, as what's bought is worn next.
        world
            .Buy(id, input.ConsumeIntegralInRange<uint32_t>(0, 9),
                 input.ConsumeIntegralInRange<uint32_t>(0, 34))
            .IgnoreError();
        world
            .MoveItem(id, any_place(), any_place(),
                      input.ConsumeIntegralInRange<uint32_t>(0, 60))
            .IgnoreError();
        break;
      case 6:
        world.UseItem(id, input.ConsumeIntegralInRange<uint32_t>(0, 30))
            .IgnoreError();
        break;
      case 7:
        world.DestroyItem(id, any_place()).IgnoreError();
        break;
      case 8:
        world
            .TakeQuest(id, input.ConsumeIntegralInRange<uint32_t>(0, 9),
                       input.ConsumeIntegralInRange<uint32_t>(0, 4))
            .IgnoreError();
        break;
      case 9:
        world
            .TurnIn(id, input.ConsumeIntegralInRange<uint32_t>(0, 9),
                    input.ConsumeIntegralInRange<uint32_t>(0, 4))
            .IgnoreError();
        break;
      case 10:
        world.Respawn(id);
        break;
      case 11:
        world.Pick(id, input.ConsumeIntegralInRange<uint32_t>(0, 9));
        break;
      case 12: {
        // Any centimetres, as a client could send, far past the land's edge
        // too.
        nanommo::protocol::Position place;
        place.set_x_cm(input.ConsumeIntegral<int32_t>());
        place.set_z_cm(input.ConsumeIntegral<int32_t>());
        world.WalkTo(id, nanommo::FromProtocol(place));
        break;
      }
      default:
        if (playing) {
          world.Leave(id);
        }
        break;
    }
  }
  for (const auto& [id, player] : world.players()) {
    // A player walks on the land, which keeps them inside its edge.
    ABSL_CHECK(player.x == nanommo::InsideEdge(*island, player.x));
    ABSL_CHECK(player.z == nanommo::InsideEdge(*island, player.z));
    ABSL_CHECK_GE(player.health, 0);
    ABSL_CHECK_LE(player.health, nanommo::MaxHealthOf(player));
    // No stack holds more than it can, nor nothing, in a slot that's there,
    // and what's worn is in a slot it goes in.
    for (const auto& [slot, stack] : player.inventory.items().bag()) {
      ABSL_CHECK_LT(slot, nanommo::kBagSlots);
      ABSL_CHECK_GE(stack.count(), 1u);
      ABSL_CHECK_LE(stack.count(),
                    nanommo::StackSize(content->items.by_id.at(stack.item())));
    }
    for (const auto& [slot, stack] : player.inventory.items().worn()) {
      ABSL_CHECK_EQ(stack.count(), 1u);
      ABSL_CHECK(nanommo::GoesIn(content->items.by_id.at(stack.item()),
                                 static_cast<nanommo::items::Slot>(slot)));
    }
    // Each quest they're on is one we have, with no more kills than it asks
    // for, and not one they've done.
    for (const auto& [quest, kills] : player.quests) {
      ABSL_CHECK_LE(kills, content->quests.at(quest).kill().count());
      ABSL_CHECK(!player.quests_done.contains(quest));
    }
  }
  return 0;
}
