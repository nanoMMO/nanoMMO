#include <cstdint>
#include <memory>
#include <string_view>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/items.h"
#include "common/protocol/messages.h"
#include "common/protocol/places.h"
#include "common/terrain/terrain.h"
#include "server/world/world.h"

namespace nanommo {
namespace {

uint32_t Petting(const Content& content) {
  for (const auto& [id, emote] : content.emotes) {
    if (emote.needs_pet()) {
      return id;
    }
  }
  return 0;
}

void Wear(World& world, std::string_view item, items::Slot slot) {
  ASSERT_TRUE(world.GiveItem(1, item, 1).ok());
  uint32_t from = 0;
  while (!world.bags().Move(1, InBag(from), Worn(slot), 0).ok()) {
    ASSERT_LT(++from, kBagSlots);
  }
}

class PettingTest : public testing::Test {
 protected:
  PettingTest() { world_.Join(1, {.name = "alice"}); }

  const std::shared_ptr<const Content> content_ =
      std::make_shared<const Content>(*ReadContent(NANOMMO_CONTENT));
  World world_{1, Terrain(), content_};
  const uint32_t petting_ = Petting(*content_);
};

TEST_F(PettingTest, NeedsAPet) {
  EXPECT_EQ(world_.Emote(1, petting_).status().message(),
            "You need a pet in your pet slot for that.");
  EXPECT_EQ(world_.players().at(1).emote, 0u);

  Wear(world_, "Kitten", items::SLOT_PET);
  const auto said = world_.Emote(1, petting_);
  ASSERT_TRUE(said.ok()) << said.status();
  EXPECT_EQ(said->english, "alice pets their Kitten.");
  EXPECT_EQ(world_.players().at(1).emote, petting_);
}

TEST_F(PettingTest, IsRefusedOnAMount) {
  Wear(world_, "Kitten", items::SLOT_PET);
  Wear(world_, "Chestnut Horse", items::SLOT_MOUNT);
  ASSERT_TRUE(world_.Ride(1).ok());
  EXPECT_EQ(world_.Emote(1, petting_).status().message(),
            "You can't, while you're riding.");
}

}  // namespace
}  // namespace nanommo
