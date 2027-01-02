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
#include "common/content/quests.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"
#include "server/world/walking.h"

// Drives World with random inputs and checks the invariants.
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, std::size_t size) {
  static const absl::NoDestructor<std::shared_ptr<const nanommo::Content>>
      loaded(std::make_shared<const nanommo::Content>(
          *nanommo::ReadContent(NANOMMO_CONTENT_FOLDER)));
  const std::shared_ptr<const nanommo::Content>& content = *loaded;
  // Built once, since terrain generation is slow.
  static const nanommo::Terrain* const island =
      new nanommo::Terrain(1, nanommo::PlainShape(content->world));
  static const absl::NoDestructor<std::shared_ptr<nanommo::Paths>> found(
      std::make_shared<nanommo::Paths>(*island));
  const std::shared_ptr<nanommo::Paths>& paths = *found;
  FuzzedDataProvider input(data, size);
  // Includes NaN and infinity.
  const auto any_float = [&input] {
    return std::bit_cast<float>(input.ConsumeIntegral<uint32_t>());
  };
  // Includes slots out of range.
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
        // Up to level 4, which unlocks the last skill.
        if (!playing) {
          world.Join(id,
                     {.name = "bot",
                      .experience = input.ConsumeIntegralInRange(0u, 999u)});
        }
        break;
      case 1:
        world.SetInput(id, any_float(), any_float(), input.ConsumeBool(),
                       input.ConsumeBool(), any_float(), 0, false, 0, 0.0f,
                       input.ConsumeBool());
        break;
      case 2:
        world.Step(std::chrono::milliseconds(50));
        break;
      case 3:
        world.UseSkill(id, input.ConsumeIntegralInRange<uint32_t>(0, 5));
        break;
      case 4:
        world.townsfolk()
            .Learn(id, input.ConsumeIntegralInRange<uint32_t>(0, 9),
                   input.ConsumeIntegralInRange<uint32_t>(0, 5))
            .IgnoreError();
        break;
      case 5:
        world.townsfolk()
            .Buy(id, input.ConsumeIntegralInRange<uint32_t>(0, 9),
                 input.ConsumeIntegralInRange<uint32_t>(0, 34))
            .IgnoreError();
        world.bags()
            .Move(id, any_place(), any_place(),
                  input.ConsumeIntegralInRange<uint32_t>(0, 60))
            .IgnoreError();
        break;
      case 6:
        world.bags()
            .Use(id, input.ConsumeIntegralInRange<uint32_t>(0, 30))
            .IgnoreError();
        break;
      case 7:
        world.bags().Destroy(id, any_place()).IgnoreError();
        break;
      case 8:
        world.quests()
            .Take(id, input.ConsumeIntegralInRange<uint32_t>(0, 9),
                  input.ConsumeIntegralInRange<uint32_t>(0, 5))
            .IgnoreError();
        world.quests()
            .Hear(id, input.ConsumeIntegralInRange<uint32_t>(0, 9),
                  input.ConsumeIntegralInRange<uint32_t>(0, 5))
            .IgnoreError();
        break;
      case 9:
        world.quests()
            .TurnIn(id, input.ConsumeIntegralInRange<uint32_t>(0, 9),
                    input.ConsumeIntegralInRange<uint32_t>(0, 5))
            .IgnoreError();
        break;
      case 10:
        world.Respawn(id);
        break;
      case 11:
        world.Pick(id, input.ConsumeIntegralInRange<uint32_t>(0, 9));
        break;
      case 12: {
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
    const nanommo::Position inside = world.ground().Inside(player.x, player.z);
    ABSL_CHECK(player.x == inside.x);
    ABSL_CHECK(player.z == inside.z);
    ABSL_CHECK_GE(player.health, 0);
    ABSL_CHECK_LE(player.health, nanommo::MaxHealthOf(player));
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
    for (const auto& [quest, saved] : player.quests) {
      const nanommo::quests::Quest& asked = content->quests.at(quest);
      ABSL_CHECK_LE(nanommo::ReachedOf(asked, saved), nanommo::GoalOf(asked));
      ABSL_CHECK(!player.quests_done.contains(quest));
    }
  }
  return 0;
}
