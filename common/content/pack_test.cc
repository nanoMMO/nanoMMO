#include "common/content/pack.h"

#include <cstdint>
#include <fstream>
#include <optional>
#include <string>
#include <utility>

#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/seal.h"

namespace {

constexpr nanommo::ContentKey kKey = *nanommo::KeyFromHex(
    "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f");

nanommo::ContentKey OtherKey() {
  nanommo::ContentKey key = kKey;
  key[0] ^= 1;
  return key;
}

// The pack's bytes in a file of the test's own, and its path.
std::string Written(const std::string& name, const std::string& bytes) {
  const std::string path = ::testing::TempDir() + name;
  std::ofstream(path, std::ios::binary) << bytes;
  return path;
}

}  // namespace

TEST(Seal, ReadsAKeyFromSixtyFourHexDigits) {
  EXPECT_EQ(kKey[0], 0x00);
  EXPECT_EQ(kKey[1], 0x01);
  EXPECT_EQ(kKey[31], 0x1f);
  // As openssl rand -hex 32 writes it, in lower case and whole.
  EXPECT_EQ(nanommo::KeyFromHex("0A"), std::nullopt);
  EXPECT_EQ(
      nanommo::KeyFromHex(
          "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F"),
      std::nullopt);
  EXPECT_EQ(
      nanommo::KeyFromHex(
          "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1"),
      std::nullopt);
  EXPECT_EQ(
      nanommo::KeyFromHex(
          "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1g"),
      std::nullopt);
}

TEST(Seal, OpensWithItsKeyAloneAndAsSealed) {
  const absl::StatusOr<std::string> sealed = nanommo::Seal("the content", kKey);
  ASSERT_TRUE(sealed.ok()) << sealed.status();
  // A nonce of 12 bytes before it and a tag of 16 after it.
  EXPECT_EQ(sealed->size(), 12u + 11u + 16u);
  EXPECT_EQ(sealed->find("the content"), std::string::npos);
  EXPECT_EQ(nanommo::Unseal(*sealed, kKey).value_or(""), "the content");
  // Each seal has a nonce of its own.
  EXPECT_NE(nanommo::Seal("the content", kKey).value_or(""), *sealed);

  EXPECT_FALSE(nanommo::Unseal(*sealed, OtherKey()).ok());
  std::string changed = *sealed;
  changed[14] = static_cast<char>(changed[14] ^ 1);
  EXPECT_FALSE(nanommo::Unseal(changed, kKey).ok());
  EXPECT_FALSE(nanommo::Unseal(sealed->substr(0, 20), kKey).ok());
}

TEST(Pack, HoldsTheContentAsTheFolderHasIt) {
  const absl::StatusOr<nanommo::Content> content =
      nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok()) << content.status();
  const absl::StatusOr<std::string> pack = nanommo::PackContent(*content, kKey);
  ASSERT_TRUE(pack.ok()) << pack.status();
  const std::string path = Written("content.pack", *pack);

  const absl::StatusOr<nanommo::Content> packed = nanommo::ReadPack(path, kKey);
  ASSERT_TRUE(packed.ok()) << packed.status();
  EXPECT_EQ(nanommo::ClientHash(*packed), nanommo::ClientHash(*content));
  EXPECT_TRUE(nanommo::CheckContent(*packed).ok());
  EXPECT_EQ(packed->items.by_id.size(), content->items.by_id.size());
  EXPECT_EQ(packed->items.starting.size(), content->items.starting.size());
  EXPECT_EQ(packed->monsters.spawns.size(), content->monsters.spawns.size());
  EXPECT_EQ(packed->monsters.bodies.size(), content->monsters.bodies.size());
  EXPECT_EQ(packed->npcs.spawns.size(), content->npcs.spawns.size());
  EXPECT_EQ(packed->skills.starting, content->skills.starting);
  EXPECT_EQ(packed->skills.attack, content->skills.attack);
  EXPECT_EQ(packed->skills.designs.size(), content->skills.designs.size());
  // The poses of fishing, which the client draws an angler with.
  EXPECT_NE(content->skills.fishing.wait(), 0u);
  EXPECT_EQ(packed->skills.fishing.SerializeAsString(),
            content->skills.fishing.SerializeAsString());
  // And the catches, which the hash leaves out.
  EXPECT_EQ(packed->world.SerializeAsString(),
            content->world.SerializeAsString());
}

TEST(Pack, RefusesAPackSealedWithAnotherKeyOrChanged) {
  const absl::StatusOr<nanommo::Content> content =
      nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok()) << content.status();
  const std::string pack = nanommo::PackContent(*content, kKey).value();
  ASSERT_TRUE(nanommo::ReadPack(Written("good.pack", pack), kKey).ok());

  const std::string other = Written("other.pack", pack);
  const absl::StatusOr<nanommo::Content> locked =
      nanommo::ReadPack(other, OtherKey());
  EXPECT_FALSE(locked.ok());
  EXPECT_EQ(locked.status().message(),
            other + ", it doesn't open with this key, or it was changed");

  std::string changed = pack;
  changed[changed.size() / 2] =
      static_cast<char>(changed[changed.size() / 2] ^ 1);
  EXPECT_FALSE(nanommo::ReadPack(Written("changed.pack", changed), kKey).ok());
  EXPECT_FALSE(
      nanommo::ReadPack(::testing::TempDir() + "missing.pack", kKey).ok());
}
