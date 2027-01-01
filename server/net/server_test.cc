#include "server/net/server.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "asio/buffer.hpp"
#include "asio/ip/address.hpp"
#include "asio/ssl/host_name_verification.hpp"
#include "asio/ssl/stream_base.hpp"
#include "asio/write.hpp"
#include "gtest/gtest.h"
#include "prometheus/text_serializer.h"

#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "server/login/accounts.h"
#include "server/login/characters.h"
#include "server/net/chat_feed.h"
#include "server/storage/battles.h"
#include "server/storage/guilds.h"
#include "server/testing/test_content.h"
#include "server/testing/test_services.h"
#include "server/world/inventory.h"
#include "server/world/walking.h"

namespace {
constexpr char kTls[] = NANOMMO_TEST_TLS "/ours/";

class TestPlayer {
 public:
  TestPlayer(asio::io_context& io, asio::ssl::context& tls, uint16_t port,
             std::string token, nanommo::Content content = {})
      : stream_(io, tls), content_(std::move(content)) {
    stream_.set_verify_callback(asio::ssl::host_name_verification("localhost"));
    stream_.lowest_layer().async_connect(
        {asio::ip::make_address("127.0.0.1"), port},
        [this, token = std::move(token)](std::error_code error) {
          if (error) {
            closed_ = true;
            return;
          }
          stream_.async_handshake(
              asio::ssl::stream_base::client,
              [this, token](std::error_code error) { Greet(token, error); });
        });
  }

  bool Sees(uint32_t id) const {
    return std::ranges::any_of(world_.players(),
                               [id](const nanommo::protocol::Player& player) {
                                 return player.id() == id;
                               });
  }

  const nanommo::protocol::World& world() const { return world_; }

  const nanommo::protocol::Inventory& bag() const { return bag_; }

  const std::map<uint32_t, nanommo::protocol::GroundItem>& drops() const {
    return drops_;
  }

  const std::map<uint32_t, uint32_t>& takers() const { return takers_; }

  const std::optional<nanommo::protocol::Harvests>& harvests() const {
    return harvests_;
  }

  void set_takes_harvests(bool takes) { takes_harvests_ = takes; }

  const std::optional<nanommo::protocol::Quests>& quests() const {
    return quests_;
  }

  const std::optional<nanommo::protocol::Guild>& guild() const {
    return guild_;
  }

  const std::optional<nanommo::protocol::GuildInvite>& invite() const {
    return invite_;
  }

  const std::optional<nanommo::protocol::Friends>& friends() const {
    return friends_;
  }

  const std::optional<nanommo::protocol::Trade>& trade() const {
    return trade_;
  }

  const std::optional<nanommo::protocol::Duel>& duel() const { return duel_; }

  const nanommo::protocol::Party& party() const { return party_; }

  const std::optional<nanommo::protocol::Move>& move() const { return move_; }

  const std::vector<std::string>& notices() const { return notices_; }

  const std::vector<nanommo::protocol::Chat>& heard() const { return heard_; }

  const std::vector<nanommo::protocol::Event>& events() const {
    return events_;
  }

  void Send(const nanommo::protocol::Input& input) {
    auto bytes = std::make_shared<const std::string>(nanommo::Frame(input));
    asio::async_write(stream_, asio::buffer(*bytes),
                      [bytes](std::error_code, std::size_t) {});
  }

  void SendTogether(const std::vector<nanommo::protocol::Input>& inputs) {
    auto bytes = std::make_shared<std::string>();
    for (const nanommo::protocol::Input& input : inputs) {
      *bytes += nanommo::Frame(input);
    }
    asio::async_write(stream_, asio::buffer(*bytes),
                      [bytes](std::error_code, std::size_t) {});
  }

  bool closed() const { return closed_; }

  void Leave() {
    std::error_code ignored;
    stream_.lowest_layer().close(ignored);
  }

  void SendAndLeave(const nanommo::protocol::Input& input) {
    auto bytes = std::make_shared<const std::string>(nanommo::Frame(input));
    asio::async_write(stream_, asio::buffer(*bytes),
                      [this, bytes](std::error_code, std::size_t) { Leave(); });
  }

 private:
  void Greet(const std::string& token, std::error_code error) {
    if (error) {
      closed_ = true;
      return;
    }
    nanommo::protocol::Hello hello;
    hello.set_token(token);
    hello.set_drops(true);
    hello.set_harvests(takes_harvests_);
    hello_ = nanommo::Frame(hello);
    asio::async_write(stream_, asio::buffer(hello_),
                      [](std::error_code, std::size_t) {});
    Read();
  }

  void Take(const nanommo::protocol::Drops& news) {
    if (news.fresh()) {
      drops_.clear();
    }
    for (const nanommo::protocol::GroundItem& drop : news.items()) {
      drops_[drop.id()] = drop;
    }
    for (int i = 0; i < news.taken_size(); ++i) {
      drops_.erase(news.taken(i));
      takers_[news.taken(i)] = news.takers(i);
    }
    for (const uint32_t gone : news.gone()) {
      drops_.erase(gone);
    }
  }

  void Read() {
    stream_.async_read_some(
        asio::buffer(buffer_), [this](std::error_code error, std::size_t size) {
          if (error) {
            closed_ = true;
            return;
          }
          reader_.Append({buffer_.data(), size});
          while (std::optional<std::string> message = reader_.Next()) {
            nanommo::protocol::World world;
            if (!world.ParseFromString(*message)) {
              continue;
            }
            if (world.has_drops()) {
              Take(world.drops());
            } else if (world.has_harvests()) {
              harvests_ = world.harvests();
            } else if (world.has_inventory()) {
              bag_ = world.inventory();
            } else if (world.has_guild()) {
              guild_ = world.guild();
            } else if (world.has_invite()) {
              invite_ = world.invite();
            } else if (world.has_friends()) {
              friends_ = world.friends();
            } else if (world.has_quests()) {
              quests_ = world.quests();
            } else if (world.has_trade()) {
              trade_ = world.trade();
            } else if (world.has_duel()) {
              duel_ = world.duel();
            } else if (world.has_party()) {
              party_ = world.party();
            } else if (world.has_move()) {
              move_ = world.move();
            } else if (!world.events().empty()) {
              events_.insert(events_.end(), world.events().begin(),
                             world.events().end());
            } else if (!world.chat().empty()) {
              for (const nanommo::protocol::Chat& line : world.chat()) {
                if (line.name().empty() && line.npc() == 0) {
                  notices_.push_back(English(line.message(), content_));
                } else {
                  heard_.push_back(line);
                }
              }
            } else {
              world_ = std::move(world);
            }
          }
          Read();
        });
  }

  nanommo::TlsStream stream_;
  nanommo::Content content_;
  std::string hello_;
  std::array<char, 4096> buffer_;
  nanommo::FrameReader reader_;
  nanommo::protocol::World world_;
  nanommo::protocol::Inventory bag_;
  std::map<uint32_t, nanommo::protocol::GroundItem> drops_;
  std::map<uint32_t, uint32_t> takers_;
  std::optional<nanommo::protocol::Harvests> harvests_;
  bool takes_harvests_ = true;
  std::optional<nanommo::protocol::Quests> quests_;
  std::optional<nanommo::protocol::Guild> guild_;
  std::optional<nanommo::protocol::GuildInvite> invite_;
  std::optional<nanommo::protocol::Friends> friends_;
  std::optional<nanommo::protocol::Trade> trade_;
  std::optional<nanommo::protocol::Duel> duel_;
  nanommo::protocol::Party party_;
  std::optional<nanommo::protocol::Move> move_;
  std::vector<std::string> notices_;
  std::vector<nanommo::protocol::Chat> heard_;
  std::vector<nanommo::protocol::Event> events_;
  bool closed_ = false;
};

nanommo::Content Heralded() {
  nanommo::Content content;
  content.npcs = *nanommo::ParseNpcs(R"pb(
    kinds {
      id: 7
      name: "Herald of Concordia"
      look { skin: 0xF1C49CFF }
    }
    spawns { kind: 7 land: "Meadows" x: 1 z: 0 }
  )pb");
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 1 name: "Concordia" color: 0x4A90E2FF herald: 7 }
  )pb");
  nanommo::campus::Base* base = content.campus.add_bases();
  base->set_faction(1);
  base->set_z(-40.0f);
  return content;
}

constexpr nanommo::Place kByTheHerald{.x = 1.5f, .z = 0.5f};

int64_t Now() { return absl::ToUnixSeconds(absl::Now()); }

std::optional<nanommo::Place> PlaceOf(const TestPlayer& player, uint32_t id) {
  for (const nanommo::protocol::Player& seen : player.world().players()) {
    if (seen.id() == id) {
      return nanommo::PlaceOf(nanommo::PositionIn(player.world(), seen));
    }
  }
  return std::nullopt;
}

std::string Millimetres(float metres) {
  return absl::StrCat(nanommo::Coordinate(metres).millimetres());
}

nanommo::protocol::Input ThrowTheSword() {
  nanommo::protocol::Input input;
  *input.mutable_item()->mutable_drop() =
      nanommo::Worn(nanommo::items::SLOT_MAIN_HAND);
  return input;
}

int Swords(const nanommo::protocol::Inventory& bag) {
  int count = 0;
  for (const auto& [slot, stack] : bag.bag()) {
    count += stack.item() == 1u ? 1 : 0;
  }
  for (const auto& [slot, stack] : bag.worn()) {
    count += stack.item() == 1u ? 1 : 0;
  }
  return count;
}

class ServerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    database_ = nanommo::testing::TestDatabase();
    redis_ = nanommo::testing::TestRedis();
    if (!database_ || !redis_) {
      GTEST_SKIP() << "set NANOMMO_MYSQL_HOST and NANOMMO_REDIS_HOST to test "
                      "the server";
    }
    alice_ = NewAccount();
    bob_ = NewAccount();
    tokens_ = std::make_unique<nanommo::Tokens>(*redis_);
    players_ = std::make_unique<nanommo::PlayerCache>(*redis_);
    storage_database_ = nanommo::testing::TestDatabase();
    storage_redis_ = nanommo::testing::TestRedis();
    ASSERT_TRUE(storage_database_ && storage_redis_);
    storage_ = std::make_unique<nanommo::StorageThread>(
        io_, *storage_database_, *storage_redis_, metrics_);
    guilds_ = std::make_unique<nanommo::Guilds>(*database_, *redis_);
    events_ = std::make_unique<nanommo::Events>(*redis_);
    server_tls_ = nanommo::ServerTls(absl::StrCat(kTls, "server.crt"),
                                     absl::StrCat(kTls, "server.key"));
    client_tls_ = nanommo::ClientTls(absl::StrCat(kTls, "ca.crt"));
    ASSERT_TRUE(server_tls_.ok() && client_tls_.ok());

    absl::StatusOr<std::unique_ptr<nanommo::Server>> server =
        Create(content_, Services());
    ASSERT_TRUE(server.ok()) << server.status();
    server_ = *std::move(server);
  }

  void TearDown() override {
    for (const uint32_t id : characters_) {
      const std::string key = absl::StrCat("player:", world_, ":", id);
      EXPECT_TRUE(redis_
                      ->Pipeline({{"DEL", key},
                                  {"SREM", "players:unsaved", key},
                                  {"SREM", "items:unsaved", key},
                                  {"DEL", absl::StrCat("guild_invite:", id)},
                                  {"DEL", LeaseKey(id)}})
                      .ok());
    }
    if (redis_) {
      EXPECT_TRUE(redis_->Command({"DEL", "fencing:" + world_}).ok());
      EXPECT_TRUE(redis_->Command({"DEL", "campus:" + world_}).ok());
      for (const nanommo::Redis::Entry& trade : Trades()) {
        EXPECT_TRUE(redis_->Command({"XDEL", "trades", trade.id}).ok());
      }
      for (const nanommo::Redis::Entry& kill : WarKills()) {
        EXPECT_TRUE(redis_->Command({"XDEL", "war_kills", kill.id}).ok());
      }
    }
    if (database_) {
      for (const uint32_t id : characters_) {
        EXPECT_TRUE(database_
                        ->Run("DELETE FROM guild_gold WHERE player = ?",
                              {absl::StrCat(id)})
                        .ok());
      }
      EXPECT_TRUE(
          database_->Run("DELETE FROM guilds WHERE world = ?", {world_}).ok());
    }
    for (const uint32_t id : accounts_) {
      EXPECT_TRUE(
          database_
              ->Run("DELETE FROM accounts WHERE id = ?", {absl::StrCat(id)})
              .ok());
    }
  }

  uint32_t NewAccount() {
    nanommo::Accounts accounts(*database_);
    const std::string name = nanommo::testing::TestName();
    const absl::StatusOr<uint32_t> account = accounts.Create(name, "hash");
    EXPECT_TRUE(account.ok()) << account.status();
    accounts_.push_back(account.value_or(0));
    const absl::StatusOr<uint32_t> id =
        nanommo::Characters(*database_).Create(accounts_.back(), world_, name);
    EXPECT_TRUE(id.ok()) << id.status();
    characters_.push_back(id.value_or(0));
    names_[characters_.back()] = name;
    return characters_.back();
  }

  std::string Token(uint32_t account) {
    const absl::StatusOr<std::string> token = tokens_->Issue(account);
    EXPECT_TRUE(token.ok()) << token.status();
    return token.value_or("");
  }

  void SetGold(uint32_t id, uint32_t gold) {
    ASSERT_TRUE(database_
                    ->Run("UPDATE players SET gold = ?, items_revision = 1 "
                          "WHERE id = ?",
                          {absl::StrCat(gold), absl::StrCat(id)})
                    .ok());
  }

  std::string LeaseKey(uint32_t id) const {
    return absl::StrCat("playing:", world_, ":", id);
  }

  std::string LeasedTo(uint32_t id) {
    const std::string lease =
        redis_->Command({"GET", LeaseKey(id)}).value_or("");
    return lease.substr(0, lease.rfind(' '));
  }

  std::vector<nanommo::Redis::Entry> Trades() {
    std::vector<nanommo::Redis::Entry> ours;
    for (nanommo::Redis::Entry& trade :
         redis_->Read({"XREAD", "COUNT", "1000", "STREAMS", "trades", "0-0"})
             .value_or(std::vector<nanommo::Redis::Entry>())) {
      if (std::ranges::find(trade.fields, world_) != trade.fields.end()) {
        ours.push_back(std::move(trade));
      }
    }
    return ours;
  }

  std::vector<nanommo::Redis::Entry> WarKills() {
    std::vector<nanommo::Redis::Entry> ours;
    for (nanommo::Redis::Entry& kill :
         redis_->Read({"XREAD", "COUNT", "1000", "STREAMS", "war_kills", "0-0"})
             .value_or(std::vector<nanommo::Redis::Entry>())) {
      if (std::ranges::find(kill.fields, world_) != kill.fields.end()) {
        ours.push_back(std::move(kill));
      }
    }
    return ours;
  }

  std::string Instance(const nanommo::Server& server) const {
    return absl::StrCat(world_, "-", server.port());
  }

  bool RunUntil(const std::function<bool()>& done,
                std::chrono::milliseconds most = std::chrono::seconds(5)) {
    const auto deadline = std::chrono::steady_clock::now() + most;
    while (!done()) {
      if (io_.run_one_until(deadline) == 0) {
        return false;
      }
    }
    return true;
  }
  void Settle() {
    RunUntil([] { return false; }, std::chrono::milliseconds(300));
  }

  std::unique_ptr<std::promise<void>> HoldStorage() {
    auto held = std::make_unique<std::promise<void>>();
    storage_->Run(
        [until = held->get_future()](nanommo::Stores&) {
          until.wait();
          return true;
        },
        [](bool) {});
    return held;
  }

  nanommo::Server::Services Services(nanommo::Battles* battles = nullptr) {
    return {.metrics = metrics_,
            .tokens = *tokens_,
            .players = *players_,
            .events = *events_,
            .storage = *storage_,
            .battles = battles};
  }

  absl::StatusOr<std::unique_ptr<nanommo::Server>> Create(
      const nanommo::Content& content,
      const nanommo::Server::Services& services) {
    return nanommo::Server::Create(
        io_, 0, *server_tls_,
        {.name = world_, .seed = 1, .interval = std::chrono::milliseconds(50)},
        content, services);
  }

  std::unique_ptr<nanommo::Server> Start(
      const nanommo::Content& content,
      const nanommo::Server::Services& services) {
    absl::StatusOr<std::unique_ptr<nanommo::Server>> server =
        Create(content, services);
    EXPECT_TRUE(server.ok()) << server.status();
    return server.ok() ? *std::move(server) : nullptr;
  }

  std::unique_ptr<nanommo::Server> Start(const nanommo::Content& content,
                                         nanommo::Battles* battles = nullptr) {
    return Start(content, Services(battles));
  }

  void Sworn(uint32_t id, nanommo::Place at, std::string_view faction = "1") {
    ASSERT_TRUE(
        redis_
            ->Pipeline(
                {{"HSET", absl::StrCat("player:", world_, ":", id), "x_mm",
                  Millimetres(at.x), "z_mm", Millimetres(at.z), "experience",
                  "0", "health", "", "land", "Meadows", "weapon", "", "skills",
                  "", "faction", std::string(faction)}})
            .ok());
  }

  std::unique_ptr<TestPlayer> MarchAlice(nanommo::Server& world,
                                         nanommo::Server& campus,
                                         const nanommo::Content& content,
                                         int64_t closes) {
    world.SetCampus(nanommo::CampusListing{
        .host = "localhost", .port = campus.port(), .closes = closes});
    Sworn(alice_, kByTheHerald);
    TestPlayer& alice = *left_.emplace_back(std::make_unique<TestPlayer>(
        io_, *client_tls_, world.port(), Token(alice_), content));
    EXPECT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
    nanommo::protocol::Input march;
    march.set_march(1);
    alice.Send(march);
    EXPECT_TRUE(RunUntil([&] { return alice.move().has_value(); }));
    if (!alice.move()) {
      return nullptr;
    }
    auto there = std::make_unique<TestPlayer>(
        io_, *client_tls_, static_cast<uint16_t>(alice.move()->port()),
        alice.move()->token(), content);
    EXPECT_TRUE(RunUntil([&] { return there->Sees(alice_); }));
    alice.Leave();
    EXPECT_TRUE(RunUntil([&] { return world.players() == 0; }));
    return there;
  }

  asio::io_context io_;
  std::unique_ptr<nanommo::Database> database_;
  std::unique_ptr<nanommo::Redis> redis_;
  std::vector<uint32_t> accounts_;
  std::vector<uint32_t> characters_;
  std::map<uint32_t, std::string> names_;
  uint32_t alice_ = 0;
  uint32_t bob_ = 0;
  std::unique_ptr<nanommo::Tokens> tokens_;
  std::unique_ptr<nanommo::PlayerCache> players_;
  std::unique_ptr<nanommo::Guilds> guilds_;
  std::unique_ptr<nanommo::Events> events_;
  const std::string world_ = nanommo::testing::TestName();
  const nanommo::Content content_{};
  nanommo::Metrics metrics_;
  absl::StatusOr<asio::ssl::context> server_tls_;
  absl::StatusOr<asio::ssl::context> client_tls_;
  std::unique_ptr<nanommo::Database> storage_database_;
  std::unique_ptr<nanommo::Redis> storage_redis_;
  std::unique_ptr<nanommo::StorageThread> storage_;
  std::unique_ptr<nanommo::Server> server_;
  std::vector<std::unique_ptr<TestPlayer>> left_;
};

}  // namespace

TEST_F(ServerTest, PlayersSeeEachOtherUntilOneLeaves) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  EXPECT_EQ(alice.world().you(), alice_);
  EXPECT_EQ(server_->players(), 1);

  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  EXPECT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));
  EXPECT_EQ(server_->players(), 2);

  bob.Leave();
  EXPECT_TRUE(
      RunUntil([&] { return server_->players() == 1 && !alice.Sees(bob_); }));
}

TEST_F(ServerTest, TakesGameMastersAloneWhereTheyAsk) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  const auto there = [&] {
    const std::optional<nanommo::Place> at = PlaceOf(alice, alice_);
    return at && std::abs(at->x - 4.0f) < 0.1f && std::abs(at->z - 3.0f) < 0.1f;
  };
  nanommo::protocol::Input teleport;
  *teleport.mutable_teleport() = nanommo::ToProtocol({.x = 4.0f, .z = 3.0f});
  nanommo::protocol::Input vanish;
  vanish.set_vanish(true);

  alice.SendTogether({teleport, vanish});
  Settle();

  server_->SetGameMasters({names_[alice_]});
  alice.Send(teleport);
  EXPECT_TRUE(RunUntil(there));
  alice.Send(vanish);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices(),
            std::vector<std::string>{"Nobody can see you now."});

  teleport.mutable_teleport()->set_x_cm(400'000);
  alice.Send(teleport);
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 2; }));
  EXPECT_EQ(alice.notices().back(), "Nobody can stand there.");
  EXPECT_TRUE(there());
}

TEST_F(ServerTest, AGameMasterComesInUnhurtAndHidesFromThePlayers) {
  server_->SetGameMasters({names_[alice_]});
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));

  EXPECT_TRUE(alice.world().game_master().invincible());
  EXPECT_FALSE(alice.world().game_master().invisible());
  EXPECT_FALSE(bob.world().has_game_master());

  nanommo::protocol::Input vanish;
  vanish.set_vanish(true);
  alice.Send(vanish);
  EXPECT_TRUE(RunUntil([&] { return !bob.Sees(alice_); }));
  EXPECT_TRUE(
      RunUntil([&] { return alice.world().game_master().invisible(); }));
  EXPECT_TRUE(alice.Sees(bob_));

  nanommo::protocol::Input shield;
  shield.set_invincible(true);
  bob.Send(shield);
  Settle();
  alice.Send(shield);
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 2; }));
  EXPECT_EQ(alice.notices().back(), "You can be hurt again.");
  EXPECT_TRUE(
      RunUntil([&] { return !alice.world().game_master().invincible(); }));

  alice.Send(vanish);
  EXPECT_TRUE(RunUntil([&] { return bob.Sees(alice_); }));
  EXPECT_TRUE(bob.notices().empty());
}

TEST_F(ServerTest, AGameMasterSummonsAPlayerBesideThem) {
  server_->SetGameMasters({names_[alice_]});
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));
  nanommo::protocol::Input teleport;
  *teleport.mutable_teleport() = nanommo::ToProtocol({.x = 4.0f, .z = 3.0f});
  nanommo::protocol::Input summon;
  summon.mutable_summon()->set_name(names_[bob_]);

  bob.Send(summon);
  Settle();
  alice.SendTogether({teleport, summon});
  EXPECT_TRUE(RunUntil([&] {
    const std::optional<nanommo::Place> at = PlaceOf(bob, bob_);
    return at && std::hypot(at->x - 4.0f, at->z - 3.0f) < 2.0f;
  }));
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(),
            absl::StrCat("You've summoned ", names_[bob_], "."));
  EXPECT_TRUE(bob.notices().empty());
}

TEST_F(ServerTest, PlayersWhoShareADungeonAreInAParty) {
  constexpr int kCrypt = 2;
  const nanommo::Gate& gate =
      *std::ranges::find(nanommo::Gates(), kCrypt, &nanommo::Gate::to);
  server_->SetGameMasters({names_[alice_]});
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));
  nanommo::protocol::Input teleport;
  *teleport.mutable_teleport() =
      nanommo::ToProtocol({.x = gate.place.x, .z = gate.place.z});
  nanommo::protocol::Input enter;
  enter.set_through(kCrypt);
  alice.SendTogether({teleport, enter});
  ASSERT_TRUE(RunUntil([&] { return alice.world().land() == kCrypt; }));
  EXPECT_EQ(alice.party().members_size(), 0);

  nanommo::protocol::Input summon;
  summon.mutable_summon()->set_name(names_[bob_]);
  alice.Send(summon);
  ASSERT_TRUE(RunUntil([&] {
    return alice.party().members_size() == 2 && bob.party().members_size() == 2;
  }));
  EXPECT_EQ(bob.party().members(0).name(), names_[alice_]);
  EXPECT_GT(bob.party().members(0).health(), 0u);

  nanommo::protocol::Input leave;
  leave.mutable_party()->set_leave(true);
  bob.Send(leave);
  ASSERT_TRUE(RunUntil([&] {
    return alice.party().members_size() == 0 && bob.party().members_size() == 0;
  }));
  Settle();
  EXPECT_EQ(bob.party().members_size(), 0);
}

TEST_F(ServerTest, SavesAWalkOnceASecondAndWhenThePlayerLeaves) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  const auto saved_x = [&] {
    int millimetres = 0;
    EXPECT_TRUE(absl::SimpleAtoi(
        redis_
            ->Command(
                {"HGET", absl::StrCat("player:", world_, ":", alice_), "x_mm"})
            .value_or("0"),
        &millimetres));
    return millimetres;
  };

  nanommo::protocol::Input east;
  east.set_x(1.0f);
  alice.Send(east);
  std::set<int> saved;
  std::set<float> seen;
  ASSERT_TRUE(RunUntil([&] {
    seen.insert(PlaceOf(alice, alice_)->x);
    if (seen.size() > 1) {
      saved.insert(saved_x());
    }
    return seen.size() > 45;
  }));
  EXPECT_GE(saved.size(), 2u);
  EXPECT_LE(saved.size(), 4u);

  alice.Leave();
  ASSERT_TRUE(RunUntil([&] { return server_->players() == 0; }));
  EXPECT_GE(saved_x(), static_cast<int>(1000.0f * *seen.rbegin()) - 10);
}

TEST_F(ServerTest, HandsItsPlayersOverToTheNextInstance) {
  absl::StatusOr<std::unique_ptr<nanommo::Server>> next =
      Create(content_, Services());
  ASSERT_TRUE(next.ok()) << next.status();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  EXPECT_EQ(LeasedTo(alice_), Instance(*server_));

  EXPECT_EQ(server_->HandOver("localhost", (*next)->port()), 1);
  EXPECT_EQ(LeasedTo(alice_), Instance(**next));
  ASSERT_TRUE(RunUntil([&] { return alice.move().has_value(); }));
  const nanommo::protocol::Move move = *alice.move();
  EXPECT_EQ(move.port(), (*next)->port());

  TestPlayer moved(io_, *client_tls_, static_cast<uint16_t>(move.port()),
                   move.token());
  EXPECT_TRUE(RunUntil([&] { return moved.Sees(alice_); }));
  alice.Leave();
  EXPECT_TRUE(RunUntil([&] { return server_->players() == 0; }));
  EXPECT_EQ(LeasedTo(alice_), Instance(**next));
}

TEST_F(ServerTest, CampusMartiusOpensWhenAnAdminCallsIt) {
  nanommo::Battles battles(*redis_);
  absl::StatusOr<std::unique_ptr<nanommo::Server>> campus =
      Create(content_, Services(&battles));
  ASSERT_TRUE(campus.ok()) << campus.status();
  EXPECT_EQ((*campus)->closes(), 0);

  const int64_t closes = absl::ToUnixSeconds(absl::Now()) + 600;
  ASSERT_TRUE(battles.Call(world_, closes).ok());
  EXPECT_TRUE(RunUntil([&] { return (*campus)->closes() == closes; }));
  EXPECT_EQ(server_->closes(), 0);

  ASSERT_TRUE(battles.Call(world_, closes - 601).ok());
  EXPECT_TRUE(RunUntil([&] { return (*campus)->closes() == 0; }));
}

TEST_F(ServerTest, CampusMartiusOpensWhenAGameMasterCallsIt) {
  nanommo::Battles battles(*redis_);
  const std::unique_ptr<nanommo::Server> campus = Start(content_, &battles);
  ASSERT_NE(campus, nullptr);
  nanommo::Server::Services services = Services();
  services.caller = &battles;
  const std::unique_ptr<nanommo::Server> server = Start(content_, services);
  ASSERT_NE(server, nullptr);
  TestPlayer alice(io_, *client_tls_, server->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  nanommo::protocol::Input battle;
  battle.set_battle(10);

  alice.Send(battle);
  Settle();
  server->SetGameMasters({names_[alice_]});
  alice.Send(battle);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices(),
            std::vector<std::string>{
                "You've called Campus Martius open for 10 minutes."});
  EXPECT_TRUE(RunUntil([&] { return campus->closes() >= Now() + 590; }));
}

TEST_F(ServerTest, AGameMasterSetsTheTimeOfDay) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  nanommo::protocol::Input noon;
  noon.mutable_time()->set_day(0.5f);
  nanommo::protocol::Input clock;
  clock.mutable_time();

  alice.Send(noon);
  EXPECT_FALSE(RunUntil([&] { return alice.world().sky().day() == 0.5f; },
                        std::chrono::milliseconds(500)));

  server_->SetGameMasters({names_[alice_]});
  alice.Send(noon);
  EXPECT_TRUE(RunUntil([&] { return alice.world().sky().day() == 0.5f; }));
  alice.Send(clock);
  EXPECT_TRUE(RunUntil([&] { return alice.world().sky().day() != 0.5f; }));
  EXPECT_TRUE(alice.notices().empty());
}

TEST_F(ServerTest, AGameMasterSetsTheWeatherAndTheWind) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  nanommo::protocol::Input ash;
  ash.mutable_weather()->set_weather(nanommo::protocol::WEATHER_ASH);
  ash.mutable_weather()->set_strength(0.5f);
  nanommo::protocol::Input gale;
  gale.mutable_weather()->mutable_wind()->set_x(20.0f);
  nanommo::protocol::Input forecast;
  forecast.mutable_weather();
  const auto sky = [&]() -> const nanommo::protocol::Sky& {
    return alice.world().sky();
  };

  alice.Send(ash);
  EXPECT_FALSE(RunUntil(
      [&] { return sky().weather() == nanommo::protocol::WEATHER_ASH; },
      std::chrono::milliseconds(500)));

  server_->SetGameMasters({names_[alice_]});
  alice.Send(ash);
  EXPECT_TRUE(RunUntil(
      [&] { return sky().weather() == nanommo::protocol::WEATHER_ASH; }));
  EXPECT_FLOAT_EQ(sky().strength(), 0.5f);
  alice.Send(gale);
  EXPECT_TRUE(RunUntil([&] { return sky().wind_x() == 20.0f; }));
  EXPECT_EQ(sky().weather(), nanommo::protocol::WEATHER_ASH);
  alice.Send(forecast);
  EXPECT_TRUE(RunUntil([&] {
    return sky().weather() != nanommo::protocol::WEATHER_ASH &&
           sky().wind_x() != 20.0f;
  }));
}

TEST_F(ServerTest, AHeraldSendsASwornPlayerToTheirBase) {
  const nanommo::Content content = Heralded();
  nanommo::Battles battles(*redis_);
  const std::unique_ptr<nanommo::Server> world = Start(content);
  const std::unique_ptr<nanommo::Server> campus = Start(content, &battles);
  const int64_t closes = Now() + 600;
  ASSERT_TRUE(battles.Call(world_, closes).ok());

  const std::unique_ptr<TestPlayer> alice =
      MarchAlice(*world, *campus, content, closes);
  ASSERT_NE(alice, nullptr);
  EXPECT_EQ(alice->world().land(), nanommo::BattleLand());
  const std::optional<nanommo::Place> at = PlaceOf(*alice, alice_);
  ASSERT_TRUE(at.has_value());
  EXPECT_FLOAT_EQ(at->x, 0.0f);
  EXPECT_FLOAT_EQ(at->z, -40.0f);
  EXPECT_EQ(LeasedTo(alice_), Instance(*campus));
  EXPECT_TRUE(RunUntil([&] { return alice->world().battle().left() > 590; }));
}

TEST_F(ServerTest, CampusMartiusSendsEveryoneBackAsItCloses) {
  const nanommo::Content content = Heralded();
  nanommo::Battles battles(*redis_);
  const std::unique_ptr<nanommo::Server> world = Start(content);
  const std::unique_ptr<nanommo::Server> campus = Start(content, &battles);
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  const std::unique_ptr<TestPlayer> alice =
      MarchAlice(*world, *campus, content, Now() + 600);
  ASSERT_NE(alice, nullptr);
  nanommo::protocol::WorldListing home;
  home.set_name(world_);
  home.set_host("localhost");
  home.set_port(world->port());
  campus->SetHome(home);

  ASSERT_TRUE(battles.Call(world_, Now() - 1).ok());
  ASSERT_TRUE(RunUntil([&] { return alice->move().has_value(); }));
  EXPECT_EQ(alice->notices().back(), "Campus Martius has closed.");
  EXPECT_EQ(alice->move()->port(), world->port());
  EXPECT_EQ(LeasedTo(alice_), Instance(*world));

  TestPlayer back(io_, *client_tls_, world->port(), alice->move()->token(),
                  content);
  ASSERT_TRUE(RunUntil([&] { return back.Sees(alice_); }));
  EXPECT_EQ(back.world().land(), 0u);
  const std::optional<nanommo::Place> at = PlaceOf(back, alice_);
  ASSERT_TRUE(at.has_value());
  EXPECT_FLOAT_EQ(at->x, kByTheHerald.x);
  EXPECT_FLOAT_EQ(at->z, kByTheHerald.z);
}

TEST_F(ServerTest, CampusMartiusCountsEachFactionsKills) {
  nanommo::Content content{.items = nanommo::testing::Sword(),
                           .skills = nanommo::testing::WithStrike({})};
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 1 name: "Concordia" color: 0x4A90E2FF herald: 7 }
    factions { id: 2 name: "Fortuna" color: 0xE8C547FF herald: 8 }
  )pb");
  for (const uint32_t faction : {1, 2}) {
    nanommo::campus::Base* base = content.campus.add_bases();
    base->set_faction(faction);
    base->set_x(static_cast<float>(faction));
  }
  ASSERT_TRUE(players_
                  ->Save(world_, {{alice_, {.faction = 1}},
                                  {bob_, {.health = 10, .faction = 2}}})
                  .ok());
  nanommo::Battles battles(*redis_);
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  const std::unique_ptr<nanommo::Server> world = Start(content);
  const std::unique_ptr<nanommo::Server> campus = Start(content, &battles);
  nanommo::protocol::WorldListing home;
  home.set_host("localhost");
  home.set_port(world->port());
  campus->SetHome(home);
  ASSERT_TRUE(RunUntil([&] { return campus->closes() > 0; }));
  TestPlayer alice(io_, *client_tls_, campus->port(), Token(alice_), content);
  TestPlayer bob(io_, *client_tls_, campus->port(), Token(bob_), content);
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));

  nanommo::protocol::Input swing;
  swing.set_attack(true);
  swing.set_target_player(bob_);
  alice.Send(swing);
  const std::string killed =
      "A fighter of Concordia killed a fighter of Fortuna.";
  ASSERT_TRUE(RunUntil([&] {
    return !bob.notices().empty() && bob.notices().back() == killed &&
           !alice.notices().empty() && alice.notices().back() == killed;
  }));
  ASSERT_TRUE(RunUntil([&] { return bob.world().battle().kills_size() == 1; }));
  EXPECT_EQ(bob.world().battle().kills().at(1), 1u);

  ASSERT_TRUE(battles.Call(world_, Now() - 1).ok());
  ASSERT_TRUE(RunUntil(
      [&] { return alice.move().has_value() && bob.move().has_value(); }));
  const std::string closed =
      "Campus Martius has closed, with Concordia ahead, on a score of 1.";
  EXPECT_EQ(alice.notices().back(), closed);
  EXPECT_EQ(bob.notices().back(), closed);

  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  ASSERT_TRUE(RunUntil([&] { return campus->closes() > 0; }));
  const uint32_t carol = NewAccount();
  ASSERT_TRUE(players_->Save(world_, {{carol, {.faction = 2}}}).ok());
  TestPlayer later(io_, *client_tls_, campus->port(), Token(carol), content);
  ASSERT_TRUE(RunUntil([&] { return later.world().battle().left() > 0; }));
  EXPECT_EQ(later.world().battle().kills_size(), 0);
}

nanommo::Content Standards() {
  nanommo::Content content{.items = nanommo::testing::Sword(),
                           .skills = nanommo::testing::WithStrike({})};
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 1 name: "Concordia" color: 0x4A90E2FF herald: 7 }
    factions { id: 2 name: "Fortuna" color: 0xE8C547FF herald: 8 }
  )pb");
  for (const uint32_t faction : {1, 2}) {
    nanommo::campus::Base* base = content.campus.add_bases();
    base->set_faction(faction);
    base->set_x(faction == 1 ? 1.0f : -1.0f);
  }
  content.monsters = *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 1
      name: "Warden"
      level: 10
      max_health: 20
      fight { damage: 1 swing_ms: 900 hit_ms: 650 reach: 1.2 sight: 3 leash: 5 }
      phases { health: 100 }
    }
    kinds {
      id: 2
      name: "Guardian"
      level: 10
      max_health: 30
      fight { damage: 1 swing_ms: 900 hit_ms: 650 reach: 1.2 sight: 3 leash: 5 }
      phases { health: 100 }
    }
  )pb");
  nanommo::campus::Point* eagle = content.campus.add_points();
  eagle->set_id(1);
  eagle->set_name("Eagle");
  eagle->set_warden(1);
  eagle->set_guardian(2);
  return content;
}

const nanommo::protocol::Monster* BossOf(const TestPlayer& player,
                                         uint32_t faction) {
  for (const nanommo::protocol::Monster& monster : player.world().monsters()) {
    if (monster.faction() == faction) {
      return &monster;
    }
  }
  return nullptr;
}

TEST_F(ServerTest, CampusMartiusShowsWhoHoldsEachStandard) {
  const nanommo::Content content = Standards();
  ASSERT_TRUE(players_->Save(world_, {{alice_, {.faction = 1}}}).ok());
  nanommo::Battles battles(*redis_);
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  const std::unique_ptr<nanommo::Server> campus = Start(content, &battles);
  ASSERT_TRUE(RunUntil([&] { return campus->closes() > 0; }));
  TestPlayer alice(io_, *client_tls_, campus->port(), Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] {
    return alice.world().battle().left() > 0 && BossOf(alice, 0) != nullptr;
  }));

  const uint32_t warden = BossOf(alice, 0)->id();
  EXPECT_EQ(alice.world().battle().points_size(), 0);

  nanommo::protocol::Input swing;
  swing.set_attack(true);
  swing.set_target(warden);
  alice.Send(swing);
  ASSERT_TRUE(
      RunUntil([&] { return alice.world().battle().points_size() == 1; }));
  EXPECT_EQ(alice.world().battle().points().at(1), 1u);
  EXPECT_TRUE(RunUntil([&] {
    return !alice.notices().empty() &&
           alice.notices().back() == "Concordia has taken the Eagle.";
  }));

  const auto guarded = [&] { return BossOf(alice, 1) != nullptr; };
  ASSERT_TRUE(RunUntil(guarded) || RunUntil(guarded));
  EXPECT_NE(BossOf(alice, 1)->id(), warden);
  EXPECT_EQ(BossOf(alice, 1)->kind(), 2u);
}

TEST_F(ServerTest, EachOpeningStartsTheFieldAgain) {
  const nanommo::Content content = Standards();
  ASSERT_TRUE(
      players_->Save(world_, {{alice_, {.faction = 1}}, {bob_, {.faction = 2}}})
          .ok());
  nanommo::Battles battles(*redis_);
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  const std::unique_ptr<nanommo::Server> campus = Start(content, &battles);
  ASSERT_TRUE(RunUntil([&] { return campus->closes() > 0; }));
  TestPlayer alice(io_, *client_tls_, campus->port(), Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return BossOf(alice, 0) != nullptr; }));
  nanommo::protocol::Input swing;
  swing.set_attack(true);
  swing.set_target(BossOf(alice, 0)->id());
  alice.Send(swing);
  ASSERT_TRUE(
      RunUntil([&] { return alice.world().battle().points_size() == 1; }));

  ASSERT_TRUE(battles.Call(world_, Now() - 1).ok());
  ASSERT_TRUE(RunUntil([&] { return campus->closes() == 0; }));
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  ASSERT_TRUE(RunUntil([&] { return campus->closes() > 0; }));
  TestPlayer bob(io_, *client_tls_, campus->port(), Token(bob_), content);
  ASSERT_TRUE(RunUntil([&] {
    return bob.world().battle().left() > 0 && BossOf(bob, 0) != nullptr;
  }));
  EXPECT_EQ(bob.world().battle().points_size(), 0);
  EXPECT_EQ(BossOf(bob, 1), nullptr);
}

TEST_F(ServerTest, ACalledBattleStaysOpenThroughAFailedRead) {
  const nanommo::Content content = Standards();
  nanommo::Battles battles(*redis_);
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  const std::unique_ptr<nanommo::Server> campus = Start(content, &battles);
  ASSERT_TRUE(RunUntil([&] { return campus->closes() > 0; }));
  const int64_t closes = campus->closes();

  ASSERT_TRUE(redis_->Command({"SET", "campus:" + world_, "soon"}).ok());
  ASSERT_FALSE(battles.Called(world_).ok());
  EXPECT_FALSE(RunUntil([&] { return campus->closes() != closes; },
                        std::chrono::milliseconds(2500)));

  ASSERT_TRUE(redis_->Command({"DEL", "campus:" + world_}).ok());
  EXPECT_TRUE(RunUntil([&] { return campus->closes() == 0; }));
}

nanommo::Content Towers() {
  nanommo::Content content = Standards();
  content.campus.clear_points();
  content.monsters.kinds[3] = nanommo::ParseMonsters(R"pb(
                                kinds {
                                  id: 3
                                  name: "Tower"
                                  level: 10
                                  max_health: 20
                                  look { tower: true height: 6 }
                                }
                              )pb")
                                  ->kinds.at(3);
  nanommo::campus::Tower* tower = content.campus.add_towers();
  tower->set_faction(2);
  tower->set_x(-2.0f);
  tower->set_kind(3);
  return content;
}

TEST_F(ServerTest, CampusMartiusNamesTheFactionAheadByItsScore) {
  const nanommo::Content content = Towers();
  ASSERT_TRUE(players_->Save(world_, {{alice_, {.faction = 1}}}).ok());
  nanommo::Battles battles(*redis_);
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  const std::unique_ptr<nanommo::Server> world = Start(content);
  const std::unique_ptr<nanommo::Server> campus = Start(content, &battles);
  nanommo::protocol::WorldListing home;
  home.set_host("localhost");
  home.set_port(world->port());
  campus->SetHome(home);
  ASSERT_TRUE(RunUntil([&] { return campus->closes() > 0; }));
  TestPlayer alice(io_, *client_tls_, campus->port(), Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] {
    return alice.world().battle().towers_size() > 0 &&
           BossOf(alice, 2) != nullptr;
  }));

  EXPECT_EQ(alice.world().battle().towers().at(2), 1u);
  EXPECT_EQ(alice.world().battle().score_size(), 0);

  nanommo::protocol::Input swing;
  swing.set_attack(true);
  swing.set_target(BossOf(alice, 2)->id());
  alice.Send(swing);
  ASSERT_TRUE(
      RunUntil([&] { return alice.world().battle().score_size() == 1; }));
  EXPECT_EQ(alice.world().battle().score().at(1), 75u);
  EXPECT_EQ(alice.world().battle().towers().at(2), 0u);
  EXPECT_TRUE(RunUntil([&] {
    return !alice.notices().empty() &&
           alice.notices().back() ==
               "Concordia has taken the last tower of Fortuna.";
  }));
  ASSERT_TRUE(RunUntil([&] {
    return BossOf(alice, 2) != nullptr &&
           BossOf(alice, 2)->motion() == nanommo::protocol::MOTION_DEAD;
  }));

  ASSERT_TRUE(battles.Call(world_, Now() - 1).ok());
  ASSERT_TRUE(RunUntil([&] { return alice.move().has_value(); }));
  EXPECT_EQ(
      alice.notices().back(),
      "Campus Martius has closed, with Concordia ahead, on a score of 75.");
}

TEST_F(ServerTest, LeavingCampusMartiusSavesWhereTheyCameFrom) {
  const nanommo::Content content = Heralded();
  nanommo::Battles battles(*redis_);
  const std::unique_ptr<nanommo::Server> world = Start(content);
  const std::unique_ptr<nanommo::Server> campus = Start(content, &battles);
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  const std::unique_ptr<TestPlayer> alice =
      MarchAlice(*world, *campus, content, Now() + 600);
  ASSERT_NE(alice, nullptr);

  const auto saved = [&] {
    return redis_
        ->Pipeline({{"HMGET", absl::StrCat("player:", world_, ":", alice_),
                     "land", "x_mm", "z_mm"}})
        .value_or(std::vector<std::vector<std::string>>{{}})
        .front();
  };
  const std::vector<std::string> by_the_herald = {
      "Meadows", Millimetres(kByTheHerald.x), Millimetres(kByTheHerald.z)};
  EXPECT_EQ(saved(), by_the_herald);

  alice->Leave();
  ASSERT_TRUE(RunUntil([&] { return campus->players() == 0; }));
  EXPECT_EQ(saved(), by_the_herald);
  TestPlayer later(io_, *client_tls_, world->port(), Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return later.Sees(alice_); }));
  EXPECT_EQ(later.world().land(), 0u);
  EXPECT_FLOAT_EQ(PlaceOf(later, alice_)->x, kByTheHerald.x);
}

TEST_F(ServerTest, NobodyMarchesWhileItsClosed) {
  const nanommo::Content content = Heralded();
  const std::unique_ptr<nanommo::Server> world = Start(content);
  Sworn(alice_, kByTheHerald);
  TestPlayer alice(io_, *client_tls_, world->port(), Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  nanommo::protocol::Input march;
  march.set_march(1);

  alice.Send(march);
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 1; }));
  EXPECT_EQ(alice.notices().back(), "Campus Martius is closed.");

  world->SetCampus(nanommo::CampusListing{
      .host = "localhost", .port = 7779, .closes = Now() + 600});
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 2; }));
  EXPECT_EQ(alice.notices().back(),
            "Campus Martius is open for 10 minutes. Each faction's herald in "
            "the Meadows sends its people there.");

  world->SetCampus(nanommo::CampusListing{
      .host = "localhost", .port = 7779, .closes = Now() + 30});
  alice.Send(march);
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 3; }));
  EXPECT_EQ(alice.notices().back(), "Campus Martius closes in under a minute.");
  EXPECT_EQ(LeasedTo(alice_), Instance(*world));
}

TEST_F(ServerTest, ItTurnsAwayThoseSwornToNone) {
  const nanommo::Content content = Heralded();
  nanommo::Battles battles(*redis_);
  const std::unique_ptr<nanommo::Server> world = Start(content);
  const std::unique_ptr<nanommo::Server> campus = Start(content, &battles);
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  world->SetCampus(nanommo::CampusListing{
      .host = "localhost", .port = campus->port(), .closes = Now() + 600});

  TestPlayer bob(io_, *client_tls_, world->port(), Token(bob_), content);
  ASSERT_TRUE(RunUntil([&] { return bob.Sees(bob_); }));
  nanommo::protocol::Input march;
  march.set_march(1);
  bob.Send(march);
  ASSERT_TRUE(RunUntil([&] { return !bob.notices().empty(); }));
  EXPECT_EQ(bob.notices().back(),
            "Only those sworn to Concordia go to Campus Martius with the "
            "Herald of Concordia.");
  bob.Leave();
  ASSERT_TRUE(RunUntil([&] { return world->players() == 0; }));

  TestPlayer straight(io_, *client_tls_, campus->port(), Token(bob_), content);
  EXPECT_TRUE(RunUntil([&] { return straight.closed(); }));
  EXPECT_EQ(campus->players(), 0);
  EXPECT_EQ(LeasedTo(bob_), "");
}

TEST_F(ServerTest, ACharacterPlaysOnOneInstanceAtATime) {
  absl::StatusOr<std::unique_ptr<nanommo::Server>> second =
      Create(content_, Services());
  ASSERT_TRUE(second.ok()) << second.status();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  TestPlayer again(io_, *client_tls_, (*second)->port(), Token(alice_));
  EXPECT_TRUE(RunUntil([&] { return again.closed(); }));
  EXPECT_EQ((*second)->players(), 0);
  EXPECT_EQ(server_->players(), 1);
  EXPECT_EQ(LeasedTo(alice_), Instance(*server_));
}

TEST_F(ServerTest, ACharacterPlaysOnAnotherInstanceOnceItLeavesTheFirst) {
  absl::StatusOr<std::unique_ptr<nanommo::Server>> second =
      Create(content_, Services());
  ASSERT_TRUE(second.ok()) << second.status();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  alice.Leave();
  ASSERT_TRUE(RunUntil([&] { return server_->players() == 0; }));

  TestPlayer later(io_, *client_tls_, (*second)->port(), Token(alice_));
  EXPECT_TRUE(RunUntil([&] { return later.Sees(alice_); }));
  EXPECT_EQ(LeasedTo(alice_), Instance(**second));
}

TEST_F(ServerTest, AnAccountPlaysOnceAtATime) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  TestPlayer again(io_, *client_tls_, server_->port(), Token(alice_));
  EXPECT_TRUE(RunUntil([&] { return again.closed(); }));
  EXPECT_EQ(server_->players(), 1);

  alice.Leave();
  ASSERT_TRUE(RunUntil([&] { return server_->players() == 0; }));
  TestPlayer later(io_, *client_tls_, server_->port(), Token(alice_));
  EXPECT_TRUE(RunUntil([&] { return later.Sees(alice_); }));
}

TEST_F(ServerTest, OneOfTwoLoginsAtOnceGetsIn) {
  const std::unique_ptr<std::promise<void>> storage = HoldStorage();
  TestPlayer first(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer second(io_, *client_tls_, server_->port(), Token(alice_));
  Settle();
  storage->set_value();

  ASSERT_TRUE(RunUntil([&] { return first.closed() || second.closed(); }));
  EXPECT_NE(first.closed(), second.closed());
  EXPECT_TRUE(
      RunUntil([&] { return first.Sees(alice_) || second.Sees(alice_); }));
  EXPECT_FALSE(RunUntil([&] { return server_->players() != 1; },
                        std::chrono::milliseconds(1500)));
}

TEST_F(ServerTest, KeepsWhatAClientSendsDuringItsLogin) {
  const std::unique_ptr<std::promise<void>> storage = HoldStorage();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  Settle();
  nanommo::protocol::Input said;
  said.set_say("first");
  nanommo::protocol::Input again;
  again.set_say("second");
  alice.SendTogether({said, again});
  Settle();
  EXPECT_EQ(server_->players(), 0);

  storage->set_value();
  ASSERT_TRUE(RunUntil([&] { return alice.heard().size() == 2; }));
  EXPECT_EQ(alice.heard()[0].text(), "first");
  EXPECT_EQ(alice.heard()[1].text(), "second");
}

TEST_F(ServerTest, TheWorldGoesOnWhileMySqlTakesItsTime) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild().has_value(); }));
  const std::unique_ptr<std::promise<void>> storage = HoldStorage();
  nanommo::protocol::Input found;
  found.mutable_guild()->set_create("Iron Wolves");
  alice.Send(found);

  std::set<int64_t> snapshots;
  RunUntil(
      [&] {
        snapshots.insert(alice.world().sent());
        return false;
      },
      std::chrono::seconds(1));
  EXPECT_GE(snapshots.size(), 10u);
  EXPECT_EQ(alice.guild()->name(), "");

  storage->set_value();
  EXPECT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));
}

TEST_F(ServerTest, AFounderWhoLeavesBeforeMySqlAnswersHasTheGuildLater) {
  nanommo::Content content;
  content.guilds.set_founding_gold(37);
  auto town = Start(content);
  SetGold(alice_, 37);
  auto alice = std::make_unique<TestPlayer>(io_, *client_tls_, town->port(),
                                            Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return alice->guild().has_value(); }));
  const std::unique_ptr<std::promise<void>> storage = HoldStorage();
  nanommo::protocol::Input found;
  found.mutable_guild()->set_create("Iron Wolves");
  alice->Send(found);
  Settle();
  alice->Leave();
  Settle();
  storage->set_value();
  ASSERT_TRUE(RunUntil([&] { return town->players() == 0; }));

  TestPlayer back(io_, *client_tls_, town->port(), Token(alice_), content);
  EXPECT_TRUE(RunUntil(
      [&] { return back.guild() && back.guild()->name() == "Iron Wolves"; }));
  ASSERT_TRUE(RunUntil([&] { return back.bag().revision() >= 2; }));
  EXPECT_EQ(back.bag().gold(), 0u);
}

TEST_F(ServerTest, HandsAFounderOverOnceMySqlHasAnswered) {
  nanommo::Content content;
  content.guilds.set_founding_gold(37);
  auto first = Start(content);
  auto next = Start(content);
  ASSERT_NE(first, nullptr);
  ASSERT_NE(next, nullptr);
  SetGold(alice_, 50);
  TestPlayer alice(io_, *client_tls_, first->port(), Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return alice.guild().has_value(); }));
  const std::string here = Instance(*first);
  auto storage = HoldStorage();
  nanommo::protocol::Input found;
  found.mutable_guild()->set_create("Iron Wolves");
  alice.Send(found);
  Settle();
  EXPECT_EQ(first->HandOver("localhost", next->port()), 0);
  Settle();
  EXPECT_FALSE(alice.move().has_value());
  EXPECT_EQ(LeasedTo(alice_), here);
  storage->set_value();
  ASSERT_TRUE(RunUntil([&] { return alice.move().has_value(); }));
  EXPECT_EQ(LeasedTo(alice_), Instance(*next));
  TestPlayer moved(io_, *client_tls_, next->port(), alice.move()->token(),
                   content);
  ASSERT_TRUE(RunUntil([&] {
    return moved.guild() && moved.guild()->name() == "Iron Wolves" &&
           moved.bag().revision() >= 2;
  }));
  EXPECT_EQ(moved.bag().gold(), 13u);
}

TEST_F(ServerTest, FailedFoundingKeepsTheGoldThroughLogout) {
  nanommo::Content content;
  content.guilds.set_founding_gold(37);
  auto town = Start(content);
  SetGold(alice_, 55);
  ASSERT_TRUE(guilds_->Create(world_, bob_, "Iron Wolves").ok());
  TestPlayer alice(io_, *client_tls_, town->port(), Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return alice.guild().has_value(); }));
  auto storage = HoldStorage();
  nanommo::protocol::Input found;
  found.mutable_guild()->set_create("Iron Wolves");
  alice.SendTogether({found, found});
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "You're doing that too fast.");
  alice.Leave();
  Settle();
  storage->set_value();
  ASSERT_TRUE(RunUntil([&] { return town->players() == 0; }));
  TestPlayer back(io_, *client_tls_, town->port(), Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return back.guild() && back.bag().revision(); }));
  EXPECT_TRUE(back.guild()->name().empty());
  EXPECT_EQ(back.bag().gold(), 55u);
}

TEST_F(ServerTest, FoundingChargesOnceAndRefusesAnUnaffordableGuild) {
  nanommo::Content content;
  content.guilds.set_founding_gold(37);
  auto town = Start(content);
  SetGold(alice_, 80);
  SetGold(bob_, 36);
  TestPlayer alice(io_, *client_tls_, town->port(), Token(alice_), content);
  TestPlayer bob(io_, *client_tls_, town->port(), Token(bob_), content);
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  nanommo::protocol::Input found;
  found.mutable_guild()->set_create("Iron Wolves");
  nanommo::protocol::Input second;
  second.mutable_guild()->set_create("Stone Bears");
  auto storage = HoldStorage();
  alice.SendTogether({found, second});
  bob.Send(second);
  ASSERT_TRUE(RunUntil(
      [&] { return !alice.notices().empty() && !bob.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "You're doing that too fast.");
  EXPECT_EQ(bob.notices().back(), "You haven't that many aurei.");
  storage->set_value();
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild()->name() == "Iron Wolves" && alice.bag().gold() == 43;
  }));
  EXPECT_EQ(bob.bag().gold(), 36u);
  EXPECT_TRUE(absl::IsNotFound(guilds_->Of(bob_).status()));
}

TEST_F(ServerTest, ALoginDuringAHandoverIsTurnedAwayWithoutItsLease) {
  const std::unique_ptr<std::promise<void>> storage = HoldStorage();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  Settle();
  EXPECT_EQ(server_->HandOver("127.0.0.1", 1), 0);
  storage->set_value();

  EXPECT_TRUE(RunUntil([&] { return alice.closed(); }));
  EXPECT_EQ(server_->players(), 0);
  EXPECT_EQ(LeasedTo(alice_), "");
}

TEST_F(ServerTest, AnInstanceDropsAPlayerWhoseLeaseItsLost) {
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  std::vector<std::unique_ptr<nanommo::Server>> instances;
  for (int i = 0; i < 2; ++i) {
    absl::StatusOr<std::unique_ptr<nanommo::Server>> instance =
        Create(gear, Services());
    ASSERT_TRUE(instance.ok()) << instance.status();
    instances.push_back(*std::move(instance));
  }
  nanommo::Server& first = *instances[0];
  nanommo::Server& second = *instances[1];
  TestPlayer alice(io_, *client_tls_, first.port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.bag().revision() > 0; }));

  ASSERT_TRUE(redis_->Command({"DEL", LeaseKey(alice_)}).ok());
  TestPlayer again(io_, *client_tls_, second.port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return again.bag().revision() > 0; }));
  EXPECT_EQ(LeasedTo(alice_), Instance(second));

  nanommo::protocol::Input stow;
  nanommo::protocol::ItemMove* sword = stow.mutable_item()->mutable_move();
  *sword->mutable_from() = nanommo::Worn(nanommo::items::SLOT_MAIN_HAND);
  *sword->mutable_to() = nanommo::InBag(1);
  alice.Send(stow);
  ASSERT_TRUE(RunUntil([&] { return alice.closed(); }));
  EXPECT_EQ(first.players(), 0);
  EXPECT_EQ(second.players(), 1);
  EXPECT_EQ(LeasedTo(alice_), Instance(second));
  EXPECT_TRUE(absl::StrContains(
      prometheus::TextSerializer().Serialize(metrics_.registry()->Collect()),
      "nanommo_players_dropped_total{why=\"lease\"} 1\n"));

  const absl::StatusOr<std::vector<std::vector<std::string>>> kept =
      redis_->Pipeline(
          {{"HGET", absl::StrCat("player:", world_, ":", alice_), "items"}});
  ASSERT_TRUE(kept.ok()) << kept.status();
  nanommo::protocol::Inventory saved;
  ASSERT_TRUE(saved.ParseFromString(kept->front().front()));
  EXPECT_TRUE(saved.worn().contains(nanommo::items::SLOT_MAIN_HAND));
  EXPECT_FALSE(saved.bag().contains(1));
}

TEST_F(ServerTest, KeepsAPlayerInADungeonOutsideIt) {
  constexpr int kCrypt = 2;
  const nanommo::Gate& gate =
      *std::ranges::find(nanommo::Gates(), kCrypt, &nanommo::Gate::to);
  const std::string key = absl::StrCat("player:", world_, ":", alice_);
  ASSERT_TRUE(
      redis_
          ->Pipeline({{"HSET", key, "x_mm", Millimetres(gate.place.x), "z_mm",
                       Millimetres(gate.place.z), "experience", "0", "health",
                       "", "land", "Meadows", "weapon", "", "skills", ""}})
          .ok());

  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  nanommo::protocol::Input input;
  input.set_through(99);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "No gate here leads there.");
  EXPECT_EQ(alice.world().land(), 0);
  input.set_through(kCrypt);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.world().land() == kCrypt; }));
  const nanommo::Place outside = nanommo::Arrival(nanommo::Twin(gate), 0.0f);
  const std::vector<std::string> expected = {"Meadows", Millimetres(outside.x),
                                             Millimetres(outside.z)};
  EXPECT_TRUE(RunUntil([&] {
    const absl::StatusOr<std::vector<std::vector<std::string>>> kept =
        redis_->Pipeline({{"HMGET", key, "land", "x_mm", "z_mm"}});
    return kept.ok() && kept->front() == expected;
  }));

  alice.Leave();
  ASSERT_TRUE(RunUntil([&] { return server_->players() == 0; }));
  TestPlayer later(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return later.Sees(alice_); }));
  EXPECT_EQ(later.world().land(), 0);
  const std::optional<nanommo::Place> there = PlaceOf(later, alice_);
  ASSERT_TRUE(there.has_value());
  EXPECT_NEAR(there->x, outside.x, 0.005f);
  EXPECT_NEAR(there->z, outside.z, 0.005f);
}

TEST_F(ServerTest, SendsEachPlayerTheirBagAsItChanges) {
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> armed =
      Create(gear, Services());
  ASSERT_TRUE(armed.ok()) << armed.status();
  TestPlayer alice(io_, *client_tls_, (*armed)->port(), Token(alice_));

  ASSERT_TRUE(RunUntil([&] { return alice.bag().revision() > 0; }));
  EXPECT_EQ(alice.bag().worn().at(nanommo::items::SLOT_MAIN_HAND).item(), 1u);
  EXPECT_EQ(alice.bag().bag().at(0).count(), 3u);

  nanommo::protocol::Input move;
  nanommo::protocol::ItemMove* potions = move.mutable_item()->mutable_move();
  *potions->mutable_from() = nanommo::InBag(0);
  *potions->mutable_to() = nanommo::InBag(4);
  potions->set_count(2);
  alice.Send(move);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().bag().contains(4); }));
  EXPECT_EQ(alice.bag().bag().at(4).count(), 2u);
  EXPECT_EQ(alice.bag().bag().at(0).count(), 1u);

  nanommo::protocol::Input drink;
  drink.mutable_item()->set_use(4);
  alice.Send(drink);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "You're at full health already.");

  const absl::StatusOr<std::vector<std::vector<std::string>>> kept =
      redis_->Pipeline(
          {{"HGET", absl::StrCat("player:", world_, ":", alice_), "items"}});
  ASSERT_TRUE(kept.ok()) << kept.status();
  nanommo::protocol::Inventory saved;
  ASSERT_TRUE(saved.ParseFromString(kept->front().front()));
  EXPECT_EQ(saved.revision(), alice.bag().revision());
}

TEST_F(ServerTest, APlayerMakesWhatARecipeMakes) {
  const nanommo::Content content{.items = nanommo::testing::Gear(),
                                 .recipes = *nanommo::ParseRecipes(R"pb(
                                   recipes {
                                     id: 1
                                     name: "Brew a Cap"
                                     inputs { item: 2 count: 2 }
                                     output { item: 4 count: 1 }
                                     seconds: 1
                                     level: 1
                                   }
                                 )pb")};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> crafty =
      Create(content, Services());
  ASSERT_TRUE(crafty.ok()) << crafty.status();
  TestPlayer alice(io_, *client_tls_, (*crafty)->port(), Token(alice_),
                   content);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().revision() > 0; }));

  nanommo::protocol::Input none;
  none.mutable_craft()->set_start(9);
  alice.Send(none);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "There's no such recipe.");

  nanommo::protocol::Input brew;
  brew.mutable_craft()->set_start(1);
  alice.Send(brew);
  ASSERT_TRUE(RunUntil([&] { return alice.world().crafting().recipe() == 1; }));
  ASSERT_TRUE(RunUntil([&] { return alice.bag().bag().contains(1); }));
  EXPECT_EQ(alice.bag().bag().at(1).item(), 4u);
  EXPECT_EQ(alice.bag().bag().at(0).count(), 1u);
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 2; }));
  EXPECT_EQ(alice.notices().back(), "You made a Cap.");
  ASSERT_TRUE(RunUntil([&] { return !alice.world().has_crafting(); }));
  const absl::StatusOr<std::vector<std::vector<std::string>>> kept =
      redis_->Pipeline(
          {{"HGET", absl::StrCat("player:", world_, ":", alice_), "items"}});
  ASSERT_TRUE(kept.ok()) << kept.status();
  nanommo::protocol::Inventory saved;
  ASSERT_TRUE(saved.ParseFromString(kept->front().front()));
  EXPECT_EQ(saved.revision(), alice.bag().revision());
}

TEST_F(ServerTest, SendsEachPlayerTheirQuestsAsTheyChange) {
  nanommo::Content content{.items = nanommo::testing::Gear(),
                           .quests = nanommo::testing::Bones()};
  content.npcs = *nanommo::ParseNpcs(R"pb(
    kinds {
      id: 1
      name: "Guard"
      look { skin: 0xF1C49CFF }
    }
    spawns { kind: 1 land: "Meadows" x: 1 z: 0 }
  )pb");
  absl::StatusOr<std::unique_ptr<nanommo::Server>> guarded =
      Create(content, Services());
  ASSERT_TRUE(guarded.ok()) << guarded.status();
  TestPlayer alice(io_, *client_tls_, (*guarded)->port(), Token(alice_),
                   content);

  ASSERT_TRUE(RunUntil([&] { return alice.quests().has_value(); }));
  EXPECT_TRUE(alice.quests()->on().empty());

  nanommo::protocol::Input take;
  take.mutable_take()->set_npc(1);
  take.mutable_take()->set_quest(1);
  alice.Send(take);
  ASSERT_TRUE(RunUntil([&] { return alice.quests()->on().contains(1); }));
  EXPECT_EQ(alice.quests()->on().at(1), 0u);

  alice.Send(take);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "You're on Bones already.");
}

TEST_F(ServerTest, SellsSeveralAtOnceAndNotTooFast) {
  nanommo::Content content{.items = nanommo::testing::Gear()};
  content.npcs = *nanommo::ParseNpcs(R"pb(
    kinds {
      id: 1
      name: "Merchant"
      look { skin: 0xF1C49CFF }
      sells { item: 2 price: 3 }
    }
    spawns { kind: 1 land: "Meadows" x: 1 z: 0 }
  )pb");
  auto shop = Start(content);
  SetGold(alice_, 600);
  TestPlayer alice(io_, *client_tls_, shop->port(), Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().gold() == 600; }));

  nanommo::protocol::Input buy;
  buy.mutable_buy()->set_npc(1);
  buy.mutable_buy()->set_item(2);
  buy.mutable_buy()->set_count(4);
  alice.Send(buy);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().gold() == 588; }));

  alice.SendTogether(std::vector(30, buy));
  ASSERT_TRUE(RunUntil([&] {
    return !alice.notices().empty() &&
           alice.notices().back() == "You're moving things too fast.";
  }));
  EXPECT_GT(alice.bag().gold(), 228u);
}

TEST_F(ServerTest, SendsWhoAPlayerHasMetForTheQuestTheyStartWith) {
  nanommo::Content content{.items = nanommo::testing::Gear(),
                           .npcs = nanommo::testing::Townsfolk(),
                           .quests = nanommo::testing::Faces()};
  nanommo::npcs::Spawn& spawn = content.npcs.spawns.emplace_back();
  spawn.set_kind(5);
  spawn.set_land("Meadows");
  spawn.set_x(1.0f);
  absl::StatusOr<std::unique_ptr<nanommo::Server>> settled =
      Create(content, Services());
  ASSERT_TRUE(settled.ok()) << settled.status();
  TestPlayer alice(io_, *client_tls_, (*settled)->port(), Token(alice_),
                   content);
  ASSERT_TRUE(RunUntil([&] {
    return alice.quests().has_value() && alice.quests()->on().contains(4);
  }));

  nanommo::protocol::Input hear;
  hear.mutable_hear()->set_npc(1);
  hear.mutable_hear()->set_quest(4);
  alice.Send(hear);
  ASSERT_TRUE(RunUntil([&] { return alice.quests()->on().at(4) == 1u; }));
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "You've met 1 of 3 for Faces.");
}

TEST_F(ServerTest, AGameMasterStartsTheQuestsOfAPlayerOver) {
  nanommo::Content content{.items = nanommo::testing::Gear(),
                           .npcs = nanommo::testing::Townsfolk(),
                           .quests = nanommo::testing::Faces()};
  nanommo::npcs::Spawn& spawn = content.npcs.spawns.emplace_back();
  spawn.set_kind(5);
  spawn.set_land("Meadows");
  spawn.set_x(1.0f);
  absl::StatusOr<std::unique_ptr<nanommo::Server>> settled =
      Create(content, Services());
  ASSERT_TRUE(settled.ok()) << settled.status();
  (*settled)->SetGameMasters({names_[bob_]});
  TestPlayer alice(io_, *client_tls_, (*settled)->port(), Token(alice_),
                   content);
  TestPlayer bob(io_, *client_tls_, (*settled)->port(), Token(bob_), content);
  ASSERT_TRUE(RunUntil([&] {
    return alice.quests().has_value() && alice.quests()->on().contains(4) &&
           bob.Sees(alice_);
  }));
  nanommo::protocol::Input hear;
  hear.mutable_hear()->set_npc(1);
  hear.mutable_hear()->set_quest(4);
  alice.Send(hear);
  ASSERT_TRUE(RunUntil([&] { return alice.quests()->on().at(4) == 1u; }));

  nanommo::protocol::Input over;
  over.set_start_over(names_[alice_]);
  alice.Send(over);
  Settle();
  EXPECT_EQ(alice.quests()->on().at(4), 1u);
  bob.Send(over);
  ASSERT_TRUE(RunUntil([&] { return alice.quests()->on().at(4) == 0u; }));
  ASSERT_TRUE(RunUntil([&] { return !bob.notices().empty(); }));
  EXPECT_EQ(bob.notices().back(),
            absl::StrCat("The quests of ", names_[alice_], " start over."));
}

TEST_F(ServerTest, RemembersACinematicThatAPlayerHasWatched) {
  nanommo::Content content;
  content.cinematics = *nanommo::ParseCinematics(R"pb(
    cinematics {
      id: 1
      name: "Dawn"
      land: "Meadows"
      new_character: true
      shots {
        orbit { radius: 5 up: 2 to: 90 }
        seconds: 5
      }
    }
  )pb");
  absl::StatusOr<std::unique_ptr<nanommo::Server>> server =
      Create(content, Services());
  ASSERT_TRUE(server.ok()) << server.status();
  TestPlayer alice(io_, *client_tls_, (*server)->port(), Token(alice_),
                   content);
  ASSERT_TRUE(RunUntil([&] { return alice.quests().has_value(); }));
  EXPECT_TRUE(alice.quests()->flags().empty());

  nanommo::protocol::Input watch;
  watch.set_watch(1);
  alice.Send(watch);
  ASSERT_TRUE(RunUntil([&] { return !alice.quests()->flags().empty(); }));
  EXPECT_EQ(alice.quests()->flags(0), nanommo::WatchedFlag(1));
}

TEST_F(ServerTest, StopsAnNpcForThePlayerWhoTalksToIt) {
  nanommo::Content content;
  content.npcs = *nanommo::ParseNpcs(R"pb(
    kinds {
      id: 1
      name: "Guard"
      look { skin: 0xF1C49CFF }
    }
    spawns {
      kind: 1
      land: "Meadows"
      x: 1
      z: 0
      route { stops { x: 1 } }
    }
  )pb");
  absl::StatusOr<std::unique_ptr<nanommo::Server>> guarded =
      Create(content, Services());
  ASSERT_TRUE(guarded.ok()) << guarded.status();
  TestPlayer alice(io_, *client_tls_, (*guarded)->port(), Token(alice_),
                   content);
  const auto guard = [&] {
    return alice.world().npcs().empty() ? nanommo::protocol::Npc()
                                        : alice.world().npcs(0);
  };
  ASSERT_TRUE(RunUntil([&] { return guard().arrives_in() > 0; }));
  EXPECT_EQ(guard().heeds(), 0u);

  nanommo::protocol::Input talk;
  talk.set_talks_to(1);
  alice.Send(talk);
  ASSERT_TRUE(RunUntil([&] { return guard().heeds() == alice_; }));
  EXPECT_EQ(guard().arrives_in(), 0u);
}

TEST_F(ServerTest, OffersStoriesWithAStorytellerAlone) {
  nanommo::Content content;
  content.npcs = *nanommo::ParseNpcs(R"pb(
    kinds {
      id: 5
      name: "Storyteller"
      talks: true
      look { skin: 0xF1C49CFF }
    }
    spawns { kind: 5 land: "Meadows" x: 1 z: 0 }
  )pb");
  nanommo::Storyteller storyteller(io_, "127.0.0.1");
  nanommo::Server::Services services = Services();
  const std::unique_ptr<nanommo::Server> silent = Start(content, services);
  services.storyteller = &storyteller;
  const std::unique_ptr<nanommo::Server> telling = Start(content, services);
  ASSERT_TRUE(silent && telling);
  TestPlayer alice(io_, *client_tls_, silent->port(), Token(alice_), content);
  TestPlayer bob(io_, *client_tls_, telling->port(), Token(bob_), content);
  ASSERT_TRUE(RunUntil([&] {
    return !alice.world().npcs().empty() && !bob.world().npcs().empty();
  }));
  EXPECT_FALSE(alice.world().npcs(0).tells_stories());
  EXPECT_TRUE(bob.world().npcs(0).tells_stories());

  nanommo::protocol::Input ask;
  ask.mutable_talk()->set_npc(alice.world().npcs(0).id());
  ask.mutable_talk()->set_words("dragon castle gold");
  alice.Send(ask);
  EXPECT_TRUE(RunUntil([&] {
    return std::ranges::any_of(
        alice.heard(), [](const nanommo::protocol::Chat& line) {
          return line.npc() == 5 &&
                 line.message().text() == "I can't think of a story right now.";
        });
  }));
}

TEST_F(ServerTest, OthersSeeYourFactionWhichStaysWithYou) {
  nanommo::Content content;
  content.npcs = *nanommo::ParseNpcs(R"pb(
    kinds {
      id: 7
      name: "Herald of Concordia"
      look { skin: 0xF1C49CFF }
    }
    spawns { kind: 7 land: "Meadows" x: 1 z: 0 }
  )pb");
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 1 name: "Concordia" color: 0x4A90E2FF herald: 7 }
  )pb");
  absl::StatusOr<std::unique_ptr<nanommo::Server>> heralded =
      Create(content, Services());
  ASSERT_TRUE(heralded.ok()) << heralded.status();
  const uint16_t port = (*heralded)->port();
  TestPlayer bob(io_, *client_tls_, port, Token(bob_), content);
  const auto sworn = [&](uint32_t faction) {
    return std::ranges::any_of(
        bob.world().players(), [&](const nanommo::protocol::Player& player) {
          return player.id() == alice_ && !player.name().empty() &&
                 player.faction() == faction;
        });
  };
  TestPlayer alice(io_, *client_tls_, port, Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return sworn(0); }));

  nanommo::protocol::Input enlist;
  enlist.set_enlist(1);
  alice.Send(enlist);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "You've joined Concordia.");
  EXPECT_TRUE(RunUntil([&] { return sworn(1); }));

  alice.Send(enlist);
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 2; }));
  EXPECT_EQ(alice.notices().back(), "You're sworn to Concordia already.");

  alice.Leave();
  ASSERT_TRUE(RunUntil([&] { return !bob.Sees(alice_); }));
  TestPlayer back(io_, *client_tls_, port, Token(alice_), content);
  EXPECT_TRUE(RunUntil([&] { return sworn(1); }));
}

TEST_F(ServerTest, ShowsEachHitToThePlayersNearIt) {
  nanommo::Content content{.items = nanommo::testing::Sword(),
                           .skills = nanommo::testing::WithStrike({})};
  content.monsters.kinds[1] = nanommo::testing::Skeleton();
  nanommo::monsters::Spawn spawn;
  spawn.set_kind(1);
  spawn.set_land("Meadows");
  spawn.set_x(1.0f);
  content.monsters.spawns.push_back(spawn);
  absl::StatusOr<std::unique_ptr<nanommo::Server>> haunted =
      Create(content, Services());
  ASSERT_TRUE(haunted.ok()) << haunted.status();
  TestPlayer alice(io_, *client_tls_, (*haunted)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*haunted)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));

  nanommo::protocol::Input swing;
  swing.set_attack(true);
  swing.set_target(1);
  alice.Send(swing);
  const auto hit = [](const TestPlayer& player) {
    return std::ranges::find(player.events(), nanommo::protocol::EVENT_HIT,
                             &nanommo::protocol::Event::kind);
  };
  ASSERT_TRUE(RunUntil([&] { return hit(bob) != bob.events().end(); }));
  EXPECT_EQ(hit(bob)->player(), alice_);
  EXPECT_EQ(hit(bob)->monster(), 1u);
  EXPECT_EQ(hit(bob)->amount(), 15u);
  EXPECT_FALSE(hit(bob)->has_roll());
  ASSERT_TRUE(RunUntil([&] { return hit(alice) != alice.events().end(); }));
  ASSERT_TRUE(hit(alice)->has_roll());
  EXPECT_EQ(hit(alice)->roll().damage(), 15u);
  EXPECT_TRUE(hit(alice)->roll().has_dodge());
}

TEST_F(ServerTest, FoundsAGuildFromTheGame) {
  nanommo::Content content;
  content.guilds.set_founding_gold(500);
  auto town = Start(content);
  ASSERT_NE(town, nullptr);
  SetGold(alice_, 500);
  SetGold(bob_, 500);
  TestPlayer alice(io_, *client_tls_, town->port(), Token(alice_), content);
  TestPlayer bob(io_, *client_tls_, town->port(), Token(bob_), content);
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  EXPECT_EQ(alice.guild()->name(), "");

  nanommo::protocol::Input found;
  found.mutable_guild()->set_create("Iron  Wolves");
  alice.Send(found);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(),
            "Guild names are letters, with one space between words.");

  found.mutable_guild()->set_create("Iron Wolves");
  alice.Send(found);
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild()->name() == "Iron Wolves" &&
           alice.bag().revision() >= 2;
  }));
  EXPECT_EQ(alice.bag().gold(), 0u);
  EXPECT_EQ(alice.guild()->rank(), nanommo::protocol::RANK_LEADER);

  found.mutable_guild()->set_create("iron wolves");
  bob.Send(found);
  ASSERT_TRUE(RunUntil([&] { return !bob.notices().empty(); }));
  EXPECT_EQ(
      bob.notices().back(),
      absl::StrCat("There's a guild called that in ", world_, " already."));
  EXPECT_EQ(bob.guild()->name(), "");
  EXPECT_EQ(bob.bag().gold(), 500u);

  found.mutable_guild()->set_create("Stone Bears");
  bob.Send(found);
  ASSERT_TRUE(RunUntil([&] {
    return bob.guild()->name() == "Stone Bears" && bob.bag().revision() >= 2;
  }));
  EXPECT_EQ(bob.bag().gold(), 0u);
}

TEST_F(ServerTest, GoldGoesThroughTheGuildsBank) {
  for (const uint32_t id : {alice_, bob_}) {
    ASSERT_TRUE(database_
                    ->Run("UPDATE players SET gold = 100, items_revision = 1 "
                          "WHERE id = ?",
                          {absl::StrCat(id)})
                    .ok());
  }
  ASSERT_TRUE(guilds_->Create(world_, alice_, "Iron Wolves").ok());
  ASSERT_TRUE(guilds_->Invite(alice_, bob_).ok());
  ASSERT_TRUE(guilds_->Accept(bob_).ok());
  nanommo::Players saver(*database_, *redis_);
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  ASSERT_TRUE(RunUntil(
      [&] { return alice.bag().gold() == 100 && bob.bag().gold() == 100; }));

  nanommo::protocol::Input input;
  input.mutable_guild()->set_deposit(101);
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] {
    return !bob.notices().empty() &&
           bob.notices().back() == "You haven't that many aurei.";
  }));
  input.mutable_guild()->set_deposit(60);
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->bank().log_size() == 1; }));
  EXPECT_EQ(alice.guild()->bank().gold(), 0u);
  EXPECT_EQ(alice.guild()->bank().log(0).at(), 0);
  EXPECT_EQ(alice.guild()->bank().log(0).name(), names_[bob_]);
  ASSERT_TRUE(RunUntil([&] { return bob.bag().gold() == 40; }));
  EXPECT_EQ(bob.bag().bank_moves_size(), 0);

  ASSERT_TRUE(saver.Flush().ok());
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->bank().gold() == 60; }));
  EXPECT_GT(alice.guild()->bank().log(0).at(), 0);

  input.mutable_guild()->set_withdraw(25);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().gold() == 125; }));
  ASSERT_TRUE(RunUntil([&] { return bob.guild()->bank().gold() == 35; }));
  EXPECT_EQ(bob.guild()->bank().log(0).gold(), -25);
  ASSERT_TRUE(saver.Flush().ok());

  input.mutable_guild()->set_disband(true);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().gold() == 160; }));
  EXPECT_EQ(bob.bag().gold(), 40u);
}

TEST_F(ServerTest, OthersSeeTheGuildWithYourName) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return bob.Sees(alice_); }));

  nanommo::protocol::Input found;
  found.mutable_guild()->set_create("Iron Wolves");
  alice.Send(found);
  EXPECT_TRUE(RunUntil([&] {
    return std::ranges::any_of(
        bob.world().players(), [&](const nanommo::protocol::Player& player) {
          return player.id() == alice_ && player.guild() == "Iron Wolves";
        });
  }));
}

TEST_F(ServerTest, AskedPlayersJoin) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  nanommo::protocol::Input found;
  found.mutable_guild()->set_create("Iron Wolves");
  alice.Send(found);
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));

  nanommo::protocol::Input ask;
  ask.mutable_guild()->set_invite(absl::AsciiStrToUpper(names_[bob_]));
  alice.Send(ask);
  ASSERT_TRUE(RunUntil([&] { return bob.invite().has_value(); }));
  EXPECT_EQ(bob.invite()->guild(), "Iron Wolves");
  EXPECT_EQ(bob.invite()->from(), names_[alice_]);

  nanommo::protocol::Input accept;
  accept.mutable_guild()->set_accept(true);
  bob.Send(accept);
  ASSERT_TRUE(RunUntil([&] { return bob.guild()->name() == "Iron Wolves"; }));
  EXPECT_EQ(bob.guild()->rank(), nanommo::protocol::RANK_MEMBER);
  const std::string joined = absl::StrCat(names_[bob_], " joined Iron Wolves.");
  EXPECT_TRUE(RunUntil([&] {
    return !alice.notices().empty() && alice.notices().back() == joined;
  }));
}

TEST_F(ServerTest, GuildChatReachesTheGuildAlone) {
  const uint32_t carol_id = NewAccount();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  TestPlayer carol(io_, *client_tls_, server_->port(), Token(carol_id));
  ASSERT_TRUE(
      RunUntil([&] { return alice.guild() && bob.guild() && carol.guild(); }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));
  input.mutable_guild()->set_invite(names_[bob_]);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.invite().has_value(); }));
  input.mutable_guild()->set_accept(true);
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.guild()->name() == "Iron Wolves"; }));

  input.mutable_guild()->set_say("meet at the Crypt gate");
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return !bob.heard().empty(); }));
  EXPECT_EQ(bob.heard().back().name(), names_[alice_]);
  EXPECT_EQ(bob.heard().back().text(), "meet at the Crypt gate");
  EXPECT_EQ(bob.heard().back().channel(), nanommo::protocol::CHANNEL_GUILD);
  nanommo::protocol::Input world;
  world.set_say("hello all");
  alice.Send(world);
  ASSERT_TRUE(RunUntil([&] { return !carol.heard().empty(); }));
  EXPECT_EQ(carol.heard().size(), 1u);
  EXPECT_EQ(carol.heard().front().text(), "hello all");
}

TEST_F(ServerTest, LeavingTakesTheTagOffAndHandsTheGuildOn) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));
  input.mutable_guild()->set_invite(names_[bob_]);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.invite().has_value(); }));
  input.mutable_guild()->set_accept(true);
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.guild()->name() == "Iron Wolves"; }));

  input.mutable_guild()->set_leave(true);
  alice.Send(input);
  EXPECT_TRUE(RunUntil([&] {
    return alice.guild()->name().empty() &&
           bob.guild()->rank() == nanommo::protocol::RANK_LEADER;
  }));
  const std::string news = absl::StrCat(names_[alice_], " left Iron Wolves. ",
                                        names_[bob_], " leads it now.");
  EXPECT_TRUE(RunUntil(
      [&] { return !bob.notices().empty() && bob.notices().back() == news; }));
}

TEST_F(ServerTest, TheRosterShowsWhosPlaying) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  auto bob = std::make_unique<TestPlayer>(io_, *client_tls_, server_->port(),
                                          Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob->guild(); }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));
  input.mutable_guild()->set_invite(names_[bob_]);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob->invite().has_value(); }));
  input.mutable_guild()->set_accept(true);
  bob->Send(input);
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild()->members_size() == 2 &&
           alice.guild()->members(1).online();
  }));
  EXPECT_EQ(alice.guild()->members(1).id(), bob_);

  bob->Leave();
  EXPECT_TRUE(RunUntil([&] {
    return alice.guild()->members_size() == 2 &&
           !alice.guild()->members(1).online();
  }));
}

TEST_F(ServerTest, TheLeaderMakesAnOfficer) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));
  input.mutable_guild()->set_invite(names_[bob_]);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.invite().has_value(); }));
  input.mutable_guild()->set_accept(true);
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.guild()->name() == "Iron Wolves"; }));

  input.mutable_guild()->set_promote(bob_);
  alice.Send(input);
  EXPECT_TRUE(RunUntil([&] {
    return bob.guild()->rank() == nanommo::protocol::RANK_OFFICER &&
           alice.guild()->members_size() == 2 &&
           alice.guild()->members(1).rank() == nanommo::protocol::RANK_OFFICER;
  }));
  const std::string news = absl::StrCat(names_[bob_], " is an officer now.");
  EXPECT_TRUE(RunUntil(
      [&] { return !bob.notices().empty() && bob.notices().back() == news; }));
}

TEST_F(ServerTest, TheLeaderRemovesAMember) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));
  input.mutable_guild()->set_invite(names_[bob_]);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.invite().has_value(); }));
  input.mutable_guild()->set_accept(true);
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.guild()->name() == "Iron Wolves"; }));

  input.mutable_guild()->set_kick(bob_);
  alice.Send(input);
  EXPECT_TRUE(RunUntil([&] {
    return bob.guild()->name().empty() && alice.guild()->members_size() == 1;
  }));
  EXPECT_TRUE(RunUntil([&] {
    return !bob.notices().empty() &&
           bob.notices().back() == "You were removed from Iron Wolves.";
  }));
}

TEST_F(ServerTest, DisbandingTakesEveryonesTagOff) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));
  input.mutable_guild()->set_invite(names_[bob_]);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.invite().has_value(); }));
  input.mutable_guild()->set_accept(true);
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob.guild()->name() == "Iron Wolves"; }));

  input.mutable_guild()->set_disband(true);
  alice.Send(input);
  EXPECT_TRUE(RunUntil([&] {
    return alice.guild()->name().empty() && bob.guild()->name().empty();
  }));
  const std::string news =
      absl::StrCat(names_[alice_], " disbanded Iron Wolves.");
  EXPECT_TRUE(RunUntil(
      [&] { return !bob.notices().empty() && bob.notices().back() == news; }));
}

TEST_F(ServerTest, TwoPlayersTrade) {
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> market =
      Create(gear, Services());
  ASSERT_TRUE(market.ok()) << market.status();
  TestPlayer alice(io_, *client_tls_, (*market)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*market)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil(
      [&] { return alice.bag().revision() > 0 && bob.bag().revision() > 0; }));

  nanommo::protocol::Input ask;
  ask.mutable_trade()->set_ask(names_[bob_]);
  alice.Send(ask);
  const std::string asked =
      absl::StrCat(names_[alice_], " asks to trade. Type /trade ",
                   names_[alice_], " to say yes.");
  ASSERT_TRUE(RunUntil(
      [&] { return !bob.notices().empty() && bob.notices().back() == asked; }));
  ask.mutable_trade()->set_ask(names_[alice_]);
  bob.Send(ask);
  ASSERT_TRUE(RunUntil([&] { return alice.trade() && bob.trade(); }));
  EXPECT_EQ(alice.trade()->partner(), names_[bob_]);
  EXPECT_EQ(bob.trade()->partner(), names_[alice_]);

  nanommo::protocol::Input offer;
  offer.mutable_trade()->mutable_offer()->add_bag(0);
  alice.Send(offer);
  ASSERT_TRUE(RunUntil([&] {
    return bob.trade()->theirs().bag().contains(0) &&
           alice.trade()->yours().bag().contains(0);
  }));
  EXPECT_EQ(bob.trade()->theirs().bag().at(0).count(), 3u);

  nanommo::protocol::Input ready;
  ready.mutable_trade()->set_ready(true);
  ready.mutable_trade()->set_revision(alice.trade()->revision());
  alice.Send(ready);
  ASSERT_TRUE(RunUntil([&] { return bob.trade()->theirs().ready(); }));
  ready.mutable_trade()->set_revision(bob.trade()->revision());
  bob.Send(ready);
  ASSERT_TRUE(RunUntil([&] {
    return bob.bag().bag().contains(0) && bob.bag().bag().at(0).count() == 6u &&
           !alice.bag().bag().contains(0);
  }));
  EXPECT_TRUE(RunUntil([&] {
    return alice.trade()->partner().empty() && bob.trade()->partner().empty();
  }));
}

TEST_F(ServerTest, ATradeAndALeaveLeaveOneSword) {
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> market =
      Create(gear, Services());
  ASSERT_TRUE(market.ok()) << market.status();
  TestPlayer alice(io_, *client_tls_, (*market)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*market)->port(), Token(bob_));
  const auto swords = [](const nanommo::protocol::Inventory& bag) {
    int count = 0;
    for (const auto& [slot, stack] : bag.bag()) {
      count += stack.item() == 1u ? 1 : 0;
    }
    for (const auto& [slot, stack] : bag.worn()) {
      count += stack.item() == 1u ? 1 : 0;
    }
    return count;
  };
  ASSERT_TRUE(RunUntil(
      [&] { return swords(alice.bag()) == 1 && swords(bob.bag()) == 1; }));
  const uint64_t serial =
      alice.bag().worn().at(nanommo::items::SLOT_MAIN_HAND).serial();

  nanommo::protocol::Input stow;
  nanommo::protocol::ItemMove* sword = stow.mutable_item()->mutable_move();
  *sword->mutable_from() = nanommo::Worn(nanommo::items::SLOT_MAIN_HAND);
  *sword->mutable_to() = nanommo::InBag(1);
  alice.Send(stow);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().bag().contains(1); }));
  nanommo::protocol::Input ask;
  ask.mutable_trade()->set_ask(names_[bob_]);
  alice.Send(ask);
  ask.mutable_trade()->set_ask(names_[alice_]);
  bob.Send(ask);
  ASSERT_TRUE(RunUntil([&] { return alice.trade() && bob.trade(); }));

  nanommo::protocol::Input offer;
  offer.mutable_trade()->mutable_offer()->add_bag(1);
  alice.Send(offer);
  ASSERT_TRUE(
      RunUntil([&] { return bob.trade()->theirs().bag().contains(1); }));
  nanommo::protocol::Input ready;
  ready.mutable_trade()->set_ready(true);
  ready.mutable_trade()->set_revision(bob.trade()->revision());
  bob.Send(ready);
  ASSERT_TRUE(RunUntil([&] { return alice.trade()->theirs().ready(); }));
  ready.mutable_trade()->set_revision(alice.trade()->revision());
  alice.SendAndLeave(ready);
  ASSERT_TRUE(RunUntil(
      [&] { return (*market)->players() == 1 && swords(bob.bag()) == 2; }));
  const std::vector<nanommo::Redis::Entry> trades = Trades();
  ASSERT_EQ(trades.size(), 1u);
  const std::vector<std::string>& fields = trades.front().fields;
  const auto field = [&fields](std::string_view name) {
    const auto found = std::ranges::find(fields, name);
    return found != fields.end() && found + 1 != fields.end() ? *(found + 1)
                                                              : "";
  };
  EXPECT_EQ(field("player"), absl::StrCat(alice_));
  EXPECT_EQ(field("partner"), absl::StrCat(bob_));
  EXPECT_TRUE(absl::StrContains(field("player_gave"), absl::StrCat(serial)));

  TestPlayer back(io_, *client_tls_, (*market)->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return back.bag().revision() > 0; }));
  EXPECT_EQ(swords(back.bag()) + swords(bob.bag()), 2);
}

TEST_F(ServerTest, AThrownSwordEndsUpInOneBag) {
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  const std::unique_ptr<nanommo::Server> server = Start(gear);
  ASSERT_TRUE(server);
  auto alice = std::make_unique<TestPlayer>(io_, *client_tls_, server->port(),
                                            Token(alice_));
  TestPlayer bob(io_, *client_tls_, server->port(), Token(bob_));
  ASSERT_TRUE(RunUntil(
      [&] { return Swords(alice->bag()) == 1 && Swords(bob.bag()) == 1; }));
  const uint64_t serial =
      alice->bag().worn().at(nanommo::items::SLOT_MAIN_HAND).serial();

  alice->Send(ThrowTheSword());
  ASSERT_TRUE(RunUntil([&] {
    return Swords(alice->bag()) == 0 && alice->drops().size() == 1 &&
           bob.drops().size() == 1;
  }));
  const uint32_t drop = bob.drops().begin()->first;
  EXPECT_EQ(bob.drops().at(drop).stack().item(), 1u);
  EXPECT_EQ(bob.drops().at(drop).stack().serial(), 0u);

  nanommo::protocol::Input take;
  take.mutable_item()->set_pick_up(drop);
  bob.Send(take);
  take.mutable_item()->set_pick_up_all(true);
  alice->Send(take);
  ASSERT_TRUE(RunUntil([&] {
    return alice->takers().contains(drop) && bob.takers().contains(drop) &&
           Swords(alice->bag()) + Swords(bob.bag()) == 2;
  }));
  const uint32_t taker = bob.takers().at(drop);
  EXPECT_EQ(taker, alice->takers().at(drop));
  EXPECT_TRUE(bob.drops().empty());
  const TestPlayer& holder = taker == bob_ ? bob : *alice;
  EXPECT_TRUE(
      std::ranges::any_of(holder.bag().bag(),
                          [serial](const auto& slot) {
                            return slot.second.serial() == serial;
                          }) ||
      std::ranges::any_of(holder.bag().worn(), [serial](const auto& slot) {
        return slot.second.serial() == serial;
      }));

  const int kept = Swords(alice->bag());
  alice->Leave();
  ASSERT_TRUE(RunUntil([&] { return server->players() == 1; }));
  alice = std::make_unique<TestPlayer>(io_, *client_tls_, server->port(),
                                       Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice->bag().revision() > 0; }));
  EXPECT_EQ(Swords(alice->bag()), kept);
}

TEST_F(ServerTest, TellsOfTheHarvestedNodesToClientsThatTakeThem) {
  const std::unique_ptr<nanommo::Server> server = Start(content_);
  ASSERT_TRUE(server);
  TestPlayer alice(io_, *client_tls_, server->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server->port(), Token(bob_));
  bob.set_takes_harvests(false);
  ASSERT_TRUE(RunUntil([&] {
    return alice.harvests().has_value() && alice.Sees(bob_) && bob.Sees(alice_);
  }));
  EXPECT_TRUE(alice.harvests()->fresh());
  EXPECT_TRUE(alice.harvests()->gone().empty());
  EXPECT_FALSE(bob.harvests().has_value());

  nanommo::protocol::Input harvest;
  harvest.set_harvest(1);
  alice.Send(harvest);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "There's nothing there.");
}

TEST_F(ServerTest, ASwordWhoseThrowIsntSavedLeavesTheGround) {
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  const std::unique_ptr<nanommo::Server> first = Start(gear);
  const std::unique_ptr<nanommo::Server> second = Start(gear);
  ASSERT_TRUE(first && second);
  TestPlayer alice(io_, *client_tls_, first->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, first->port(), Token(bob_));
  ASSERT_TRUE(RunUntil(
      [&] { return Swords(alice.bag()) == 1 && Swords(bob.bag()) == 1; }));

  ASSERT_TRUE(redis_->Command({"DEL", LeaseKey(alice_)}).ok());
  TestPlayer again(io_, *client_tls_, second->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return again.bag().revision() > 0; }));

  alice.Send(ThrowTheSword());
  ASSERT_TRUE(RunUntil([&] { return alice.closed(); }));
  nanommo::protocol::Input take;
  take.mutable_item()->set_pick_up_all(true);
  bob.Send(take);
  ASSERT_TRUE(RunUntil([&] { return !bob.notices().empty(); }));
  EXPECT_EQ(bob.notices().back(), "There's nothing there.");
  EXPECT_TRUE(bob.drops().empty());
  EXPECT_EQ(Swords(again.bag()) + Swords(bob.bag()), 2);
}

TEST_F(ServerTest, ATradeRedisCantTakeIsCalledOff) {
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  const std::unique_ptr<nanommo::Redis> hasty =
      nanommo::testing::TestRedis(nanommo::RedisTimeouts{});
  nanommo::PlayerCache players(*hasty);
  absl::StatusOr<std::unique_ptr<nanommo::Server>> market =
      Create(gear, {.metrics = metrics_,
                    .tokens = *tokens_,
                    .players = players,
                    .events = *events_,
                    .storage = *storage_});
  ASSERT_TRUE(market.ok()) << market.status();
  TestPlayer alice(io_, *client_tls_, (*market)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*market)->port(), Token(bob_));
  const auto swords = [](const nanommo::protocol::Inventory& bag) {
    int count = 0;
    for (const auto& [slot, stack] : bag.bag()) {
      count += stack.item() == 1u ? 1 : 0;
    }
    for (const auto& [slot, stack] : bag.worn()) {
      count += stack.item() == 1u ? 1 : 0;
    }
    return count;
  };
  ASSERT_TRUE(RunUntil(
      [&] { return swords(alice.bag()) == 1 && swords(bob.bag()) == 1; }));
  nanommo::protocol::Input stow;
  nanommo::protocol::ItemMove* sword = stow.mutable_item()->mutable_move();
  *sword->mutable_from() = nanommo::Worn(nanommo::items::SLOT_MAIN_HAND);
  *sword->mutable_to() = nanommo::InBag(1);
  alice.Send(stow);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().bag().contains(1); }));
  nanommo::protocol::Input ask;
  ask.mutable_trade()->set_ask(names_[bob_]);
  alice.Send(ask);
  ask.mutable_trade()->set_ask(names_[alice_]);
  bob.Send(ask);
  ASSERT_TRUE(RunUntil([&] { return alice.trade() && bob.trade(); }));
  nanommo::protocol::Input offer;
  offer.mutable_trade()->mutable_offer()->add_bag(1);
  alice.Send(offer);
  ASSERT_TRUE(
      RunUntil([&] { return bob.trade()->theirs().bag().contains(1); }));
  nanommo::protocol::Input ready;
  ready.mutable_trade()->set_ready(true);
  ready.mutable_trade()->set_revision(bob.trade()->revision());
  bob.Send(ready);
  ASSERT_TRUE(RunUntil([&] { return alice.trade()->theirs().ready(); }));

  ASSERT_TRUE(redis_->Command({"CLIENT", "PAUSE", "600", "WRITE"}).ok());
  ready.mutable_trade()->set_revision(alice.trade()->revision());
  alice.SendAndLeave(ready);
  ASSERT_TRUE(
      RunUntil([&] { return (*market)->players() == 0 && bob.closed(); }));
  EXPECT_TRUE(absl::StrContains(
      prometheus::TextSerializer().Serialize(metrics_.registry()->Collect()),
      "nanommo_players_dropped_total{why=\"trade\"} 2\n"));

  std::this_thread::sleep_for(std::chrono::milliseconds(1500));
  TestPlayer alice_back(io_, *client_tls_, (*market)->port(), Token(alice_));
  TestPlayer bob_back(io_, *client_tls_, (*market)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] {
    return alice_back.bag().revision() > 0 && bob_back.bag().revision() > 0;
  }));
  EXPECT_EQ(swords(alice_back.bag()) + swords(bob_back.bag()), 2);
}

TEST_F(ServerTest, TwoPlayersDuel) {
  const nanommo::Content swords{.items = nanommo::testing::Sword(),
                                .skills = nanommo::testing::WithStrike({})};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> arena =
      Create(swords, Services());
  ASSERT_TRUE(arena.ok()) << arena.status();
  TestPlayer alice(io_, *client_tls_, (*arena)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*arena)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));
  const auto in = [](const TestPlayer& player,
                     nanommo::protocol::DuelState state) {
    return player.duel() && player.duel()->state() == state;
  };

  nanommo::protocol::Input ask;
  ask.mutable_duel()->set_ask(names_[bob_]);
  alice.Send(ask);
  ASSERT_TRUE(RunUntil([&] {
    return in(alice, nanommo::protocol::DUEL_ASKING) &&
           in(bob, nanommo::protocol::DUEL_ASKED);
  }));
  EXPECT_EQ(bob.duel()->opponent(), names_[alice_]);
  EXPECT_EQ(bob.notices().back(),
            absl::StrCat(names_[alice_],
                         " asks you to duel. Type /duel yes to say yes."));
  nanommo::protocol::Input yes;
  yes.mutable_duel()->set_accept(true);
  bob.Send(yes);

  ASSERT_TRUE(
      RunUntil([&] { return in(alice, nanommo::protocol::DUEL_COUNTDOWN); }));
  EXPECT_LE(alice.duel()->countdown(), 3000u);
  ASSERT_TRUE(RunUntil([&] {
    return in(alice, nanommo::protocol::DUEL_FIGHTING) &&
           in(bob, nanommo::protocol::DUEL_FIGHTING);
  }));
  EXPECT_EQ(alice.duel()->opponent_id(), bob_);

  nanommo::protocol::Input swing;
  swing.set_attack(true);
  swing.set_target_player(bob_);
  alice.Send(swing);
  ASSERT_TRUE(RunUntil([&] {
    return std::ranges::any_of(
        bob.events(), [&](const nanommo::protocol::Event& event) {
          return event.kind() == nanommo::protocol::EVENT_HURT &&
                 event.player() == bob_ && event.amount() == 15u;
        });
  }));

  nanommo::protocol::Input yield;
  yield.mutable_duel()->set_yield(true);
  bob.Send(yield);
  ASSERT_TRUE(RunUntil([&] {
    return in(alice, nanommo::protocol::DUEL_NONE) &&
           in(bob, nanommo::protocol::DUEL_NONE) && !alice.notices().empty() &&
           alice.notices().back() ==
               absl::StrCat("You won the duel against ", names_[bob_], ".");
  }));
  EXPECT_EQ(bob.notices().back(),
            absl::StrCat(names_[alice_], " won the duel."));

  alice.Send(ask);
  ASSERT_TRUE(RunUntil([&] { return in(bob, nanommo::protocol::DUEL_ASKED); }));
  alice.Leave();
  EXPECT_TRUE(RunUntil([&] {
    return in(bob, nanommo::protocol::DUEL_NONE) &&
           bob.notices().back() ==
               absl::StrCat(names_[alice_], " has gone, so the duel's off.");
  }));
}

TEST_F(ServerTest, HandingPlayersOverCallsTheirDuelOff) {
  absl::StatusOr<std::unique_ptr<nanommo::Server>> next =
      Create(content_, Services());
  ASSERT_TRUE(next.ok()) << next.status();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));
  nanommo::protocol::Input ask;
  ask.mutable_duel()->set_ask(names_[bob_]);
  alice.Send(ask);
  ASSERT_TRUE(RunUntil([&] { return bob.duel().has_value(); }));

  EXPECT_EQ(server_->HandOver("localhost", (*next)->port()), 2);
  ASSERT_TRUE(RunUntil(
      [&] { return alice.move().has_value() && bob.move().has_value(); }));
  const std::string off =
      "The duel's off, as the world moves to its next instance.";
  EXPECT_EQ(alice.notices().back(), off);
  EXPECT_EQ(bob.notices().back(), off);
  EXPECT_TRUE(alice.duel()->opponent().empty());
  EXPECT_TRUE(bob.duel()->opponent().empty());
}

TEST_F(ServerTest, ADuelBlowLandsWhereTheClientDrewThemUpToTheMost) {
  const nanommo::Content daggers{
      .items = *nanommo::ParseItems(R"pb(
        starting { item: 1 }
        items {
          id: 1
          weapon { reach: 1.6 swing_ms: 500 hit_ms: 50 damage: 15 }
          equip { slot: SLOT_MAIN_HAND }
        }
      )pb"),
      .skills = nanommo::testing::WithStrike({})};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> arena =
      Create(daggers, Services());
  ASSERT_TRUE(arena.ok()) << arena.status();
  TestPlayer alice(io_, *client_tls_, (*arena)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*arena)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));
  nanommo::protocol::Input ask;
  ask.mutable_duel()->set_ask(names_[bob_]);
  alice.Send(ask);
  ASSERT_TRUE(RunUntil([&] { return bob.duel().has_value(); }));
  nanommo::protocol::Input yes;
  yes.mutable_duel()->set_accept(true);
  bob.Send(yes);
  ASSERT_TRUE(RunUntil([&] {
    return alice.duel() &&
           alice.duel()->state() == nanommo::protocol::DUEL_FIGHTING;
  }));
  const auto apart = [&] {
    std::map<uint32_t, std::pair<float, float>> at;
    for (const nanommo::protocol::Player& player : alice.world().players()) {
      const nanommo::Place place =
          nanommo::PlaceOf(nanommo::PositionIn(alice.world(), player));
      at[player.id()] = {place.x, place.z};
    }
    return std::hypot(at[bob_].first - at[alice_].first,
                      at[bob_].second - at[alice_].second);
  };
  const auto swinging = [&] {
    return std::ranges::any_of(
        alice.world().players(), [&](const nanommo::protocol::Player& player) {
          return player.id() == alice_ &&
                 player.motion() == nanommo::protocol::MOTION_SKILL;
        });
  };
  const auto landed = [&] {
    return std::ranges::count_if(
        alice.events(), [&](const nanommo::protocol::Event& event) {
          return event.kind() == nanommo::protocol::EVENT_HURT &&
                 event.player() == bob_;
        });
  };

  nanommo::protocol::Input run;
  run.set_x(-1.0f);
  run.set_run(true);
  bob.Send(run);
  ASSERT_TRUE(RunUntil([&] { return apart() > 1.6f; }));
  nanommo::protocol::Input swing;
  swing.set_attack(true);
  swing.set_target_player(bob_);
  swing.set_sequence(1);
  swing.set_drawn(alice.world().sent() - 150'000);
  alice.Send(swing);
  ASSERT_TRUE(RunUntil([&] { return landed() == 1; }));
  nanommo::protocol::Input stop;
  stop.set_sequence(2);
  alice.Send(stop);

  ASSERT_TRUE(RunUntil([&] { return !swinging() && apart() > 3.0f; }));
  swing.set_sequence(3);
  swing.set_drawn(alice.world().sent() - 1'000'000);
  alice.Send(swing);
  const int64_t from = alice.world().sent();
  ASSERT_TRUE(RunUntil([&] { return alice.world().sent() - from >= 500'000; }));
  EXPECT_EQ(landed(), 1);
}

TEST_F(ServerTest, GuildsGoToWarAndTheirPlayersKillEachOther) {
  ASSERT_TRUE(players_->Save(world_, {{bob_, {.health = 10}}}).ok());
  const nanommo::Content swords{.items = nanommo::testing::Sword(),
                                .skills = nanommo::testing::WithStrike({})};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> arena =
      Create(swords, Services());
  ASSERT_TRUE(arena.ok()) << arena.status();
  TestPlayer alice(io_, *client_tls_, (*arena)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*arena)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild() && bob.guild() && alice.Sees(bob_) && bob.Sees(alice_);
  }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  input.mutable_guild()->set_create("Stone Bears");
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild()->name() == "Iron Wolves" &&
           bob.guild()->name() == "Stone Bears";
  }));

  input.mutable_guild()->set_war("stone bears");
  alice.Send(input);
  const std::string asked =
      "Iron Wolves asks Stone Bears to war. Your leader types /war Iron "
      "Wolves to say yes.";
  ASSERT_TRUE(RunUntil(
      [&] { return !bob.notices().empty() && bob.notices().back() == asked; }));
  input.mutable_guild()->set_war("Iron Wolves");
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild()->war().enemy() == "Stone Bears" &&
           bob.guild()->war().enemy() == "Iron Wolves";
  }));
  const std::string started =
      "Iron Wolves and Stone Bears are at war, for 30 minutes.";
  EXPECT_EQ(alice.notices().back(), started);
  EXPECT_EQ(bob.notices().back(), started);
  EXPECT_GT(alice.guild()->war().left(), 1790u);

  nanommo::protocol::Input swing;
  swing.set_attack(true);
  swing.set_target_player(bob_);
  alice.Send(swing);
  const std::string killed =
      absl::StrCat(names_[alice_], " killed ", names_[bob_], ".");
  ASSERT_TRUE(RunUntil([&] {
    return !bob.notices().empty() && bob.notices().back() == killed &&
           alice.notices().back() == killed;
  }));
  const auto find = [](const TestPlayer& player,
                       nanommo::protocol::EventKind kind) {
    return std::ranges::find(player.events(), kind,
                             &nanommo::protocol::Event::kind);
  };
  using nanommo::protocol::EVENT_DEATH;
  ASSERT_TRUE(
      RunUntil([&] { return find(bob, EVENT_DEATH) != bob.events().end(); }));
  EXPECT_EQ(nanommo::English(find(bob, EVENT_DEATH)->message(), swords),
            absl::StrCat("You were slain by ", names_[alice_], "."));
  // The blow and the death leave the server in one message.
  ASSERT_TRUE(RunUntil([&] {
    return find(alice, nanommo::protocol::EVENT_HURT) != alice.events().end();
  }));
  EXPECT_EQ(find(alice, EVENT_DEATH), alice.events().end());
  EXPECT_TRUE(absl::StrContains(
      prometheus::TextSerializer().Serialize(metrics_.registry()->Collect()),
      "nanommo_war_kills_total 1\n"));

  const std::vector<nanommo::Redis::Entry> kills = WarKills();
  ASSERT_EQ(kills.size(), 1u);
  const std::vector<std::string>& fields = kills.front().fields;
  const auto field = [&fields](std::string_view name) {
    const auto found = std::ranges::find(fields, name);
    return found != fields.end() && found + 1 != fields.end() ? *(found + 1)
                                                              : "";
  };
  EXPECT_EQ(field("id").size(), 64u);
  EXPECT_EQ(field("killer"), absl::StrCat(alice_));
  EXPECT_EQ(field("victim"), absl::StrCat(bob_));
  EXPECT_EQ(field("guild"), absl::StrCat(guilds_->Of(alice_)->guild));
  ASSERT_TRUE(nanommo::Players(*database_, *redis_).Flush().ok());
  const auto scored = [&] {
    return alice.guild()->war().kills() == 1 &&
           bob.guild()->war().enemy_kills() == 1;
  };
  EXPECT_TRUE(RunUntil(scored) || RunUntil(scored));
  EXPECT_EQ(bob.guild()->war().kills(), 0u);
}

TEST_F(ServerTest, AWarStartedElsewhereTakesEffectUntilItsTimeIsUp) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  input.mutable_guild()->set_create("Stone Bears");
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild()->name() == "Iron Wolves" &&
           bob.guild()->name() == "Stone Bears";
  }));

  ASSERT_TRUE(guilds_->AskToWar(world_, alice_, "Stone Bears").ok());
  const absl::StatusOr<nanommo::War> war =
      guilds_->AskToWar(world_, bob_, "Iron Wolves");
  ASSERT_TRUE(war.ok()) << war.status();
  const auto at_war = [&] {
    return alice.guild()->war().enemy() == "Stone Bears" &&
           bob.guild()->war().enemy() == "Iron Wolves";
  };
  ASSERT_TRUE(RunUntil(at_war) || RunUntil(at_war));

  ASSERT_TRUE(database_
                  ->Run("UPDATE guild_wars SET ends_at = NOW() - INTERVAL 1 "
                        "SECOND WHERE id = ?",
                        {absl::StrCat(war->id)})
                  .ok());
  const std::string over =
      "The war between Iron Wolves and Stone Bears is over.";
  const auto ended = [&] {
    return !alice.notices().empty() && alice.notices().back() == over &&
           !bob.notices().empty() && bob.notices().back() == over &&
           alice.guild()->war().enemy().empty() &&
           bob.guild()->war().enemy().empty();
  };
  EXPECT_TRUE(RunUntil(ended) || RunUntil(ended));

  EXPECT_FALSE(alice.guild()->has_last_war());
  const auto decided = [&] {
    return alice.guild()->last_war().enemy() == "Stone Bears" &&
           bob.guild()->last_war().enemy() == "Iron Wolves";
  };
  EXPECT_TRUE(RunUntil(decided,
                       nanommo::Guilds::kWarSettles + std::chrono::seconds(2)));
  EXPECT_GT(alice.guild()->last_war().ended(), 0);
}

TEST_F(ServerTest, AGuildAtWarSharesAPartyWithWhoeverLogsInLater) {
  const uint32_t carol_id = NewAccount();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  auto bob = std::make_unique<TestPlayer>(io_, *client_tls_, server_->port(),
                                          Token(bob_));
  TestPlayer carol(io_, *client_tls_, server_->port(), Token(carol_id));
  ASSERT_TRUE(
      RunUntil([&] { return alice.guild() && bob->guild() && carol.guild(); }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  input.mutable_guild()->set_create("Stone Bears");
  carol.Send(input);
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild()->name() == "Iron Wolves" &&
           carol.guild()->name() == "Stone Bears";
  }));
  input.mutable_guild()->set_invite(names_[bob_]);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob->invite().has_value(); }));
  input.mutable_guild()->set_accept(true);
  bob->Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob->guild()->name() == "Iron Wolves"; }));

  ASSERT_TRUE(guilds_->AskToWar(world_, alice_, "Stone Bears").ok());
  const absl::StatusOr<nanommo::War> war =
      guilds_->AskToWar(world_, carol_id, "Iron Wolves");
  ASSERT_TRUE(war.ok()) << war.status();
  const auto together = [&] {
    return alice.party().members_size() == 2 &&
           bob->party().members_size() == 2;
  };
  ASSERT_TRUE(RunUntil(together) || RunUntil(together));
  EXPECT_EQ(bob->party().members(0).name(), names_[alice_]);
  EXPECT_EQ(carol.party().members_size(), 0);

  bob->Leave();
  ASSERT_TRUE(RunUntil(
      [&] { return bob->closed() && alice.party().members_size() == 0; }));
  bob = std::make_unique<TestPlayer>(io_, *client_tls_, server_->port(),
                                     Token(bob_));
  ASSERT_TRUE(RunUntil(together));

  ASSERT_TRUE(database_
                  ->Run("UPDATE guild_wars SET ends_at = NOW() - INTERVAL 1 "
                        "SECOND WHERE id = ?",
                        {absl::StrCat(war->id)})
                  .ok());
  const auto apart = [&] {
    return alice.party().members_size() == 0 &&
           bob->party().members_size() == 0;
  };
  EXPECT_TRUE(RunUntil(apart) || RunUntil(apart));
}

TEST_F(ServerTest, AppliesNumberedInputsOneATickInOrder) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  std::vector<nanommo::protocol::Input> held(3);
  for (uint32_t sequence = 1; sequence <= 3; ++sequence) {
    held[sequence - 1].set_x(1.0f);
    held[sequence - 1].set_sequence(sequence);
  }
  alice.SendTogether(held);
  std::set<uint32_t> seen;
  EXPECT_TRUE(RunUntil([&] {
    seen.insert(alice.world().acked());
    return alice.world().acked() == 3;
  }));
  EXPECT_TRUE(seen.contains(1) && seen.contains(2));
}

TEST_F(ServerTest, DrainsAQueueABurstLeftFull) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  std::vector<nanommo::protocol::Input> held(3);
  for (uint32_t sequence = 1; sequence <= 3; ++sequence) {
    held[sequence - 1].set_sequence(sequence);
  }
  alice.SendTogether(held);
  uint32_t sequence = 3;
  int64_t last = alice.world().sent();
  EXPECT_TRUE(RunUntil([&] {
    if (alice.world().sent() == last) {
      return false;
    }
    last = alice.world().sent();
    if (sequence > 3 && alice.world().acked() == sequence) {
      return true;
    }
    nanommo::protocol::Input next;
    next.set_sequence(++sequence);
    alice.Send(next);
    return false;
  }));
}

TEST_F(ServerTest, DrainsNothingFromAClientThatKeepsUp) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  uint32_t sequence = 0;
  int64_t last = alice.world().sent();
  std::set<uint32_t> seen;
  EXPECT_TRUE(RunUntil([&] {
    if (alice.world().sent() == last) {
      return false;
    }
    last = alice.world().sent();
    seen.insert(alice.world().acked());
    if (sequence == 40) {
      return true;
    }
    nanommo::protocol::Input next;
    next.set_sequence(++sequence);
    alice.Send(next);
    return false;
  }));
  for (uint32_t applied = 1; applied < 40; ++applied) {
    EXPECT_TRUE(seen.contains(applied)) << applied;
  }
}

TEST_F(ServerTest, MoreInputsThanTicksDontRunFaster) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  const auto place = [&] {
    for (const nanommo::protocol::Player& player : alice.world().players()) {
      if (player.id() == alice_) {
        const nanommo::Place at =
            nanommo::PlaceOf(nanommo::PositionIn(alice.world(), player));
        return std::pair{at.x, at.z};
      }
    }
    return std::pair{0.0f, 0.0f};
  };

  const auto [from_x, from_z] = place();
  const int64_t from = alice.world().sent();
  int64_t last = from;
  uint32_t sequence = 0;
  EXPECT_TRUE(RunUntil([&] {
    if (alice.world().sent() == last) {
      return false;
    }
    last = alice.world().sent();
    if (last - from >= 2'000'000) {
      return true;
    }
    std::vector<nanommo::protocol::Input> three(3);
    for (nanommo::protocol::Input& input : three) {
      input.set_x(1.0f);
      input.set_run(true);
      input.set_sequence(++sequence);
    }
    alice.SendTogether(three);
    return false;
  }));
  const auto [to_x, to_z] = place();
  const double speed = std::hypot(to_x - from_x, to_z - from_z) /
                       (static_cast<double>(last - from) / 1e6);
  EXPECT_GT(speed, nanommo::kRunSpeed * 0.5);
  EXPECT_LE(speed, nanommo::kRunSpeed * 1.05);
}

TEST_F(ServerTest, CatchesUpWithAClientItFellBehind) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  std::vector<nanommo::protocol::Input> held(5);
  for (uint32_t sequence = 1; sequence <= 5; ++sequence) {
    held[sequence - 1].set_sequence(sequence);
  }
  alice.SendTogether(held);
  std::set<uint32_t> seen;
  EXPECT_TRUE(RunUntil([&] {
    seen.insert(alice.world().acked());
    return alice.world().acked() == 5;
  }));
  EXPECT_FALSE(seen.contains(1));
}

TEST_F(ServerTest, LeavesOutWhatHasntChangedSinceTheWorldTheClientHas) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_); }));

  // Two who join at one place first move apart.
  nanommo::protocol::Input input;
  EXPECT_TRUE(RunUntil([&] {
    if (input.seen() != alice.world().sent()) {
      input.set_seen(alice.world().sent());
      alice.Send(input);
    }
    const auto& still = alice.world().still_players();
    return std::ranges::find(still, bob_) != still.end() && !alice.Sees(bob_);
  }));
}

TEST_F(ServerTest, AMarkedLineCarriesWhereItsSpeakerStands) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && bob.guild(); }));
  nanommo::protocol::Input input;
  input.set_say("meet me at {}");
  input.set_mark(true);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return !bob.heard().empty(); }));
  const nanommo::protocol::Chat& line = bob.heard().back();
  EXPECT_EQ(line.text(), "meet me at {}");
  ASSERT_TRUE(line.has_mark());
  EXPECT_EQ(line.mark().land(), 0u);
  EXPECT_LT(std::abs(line.mark().x()), 100.0f);
  EXPECT_LT(std::abs(line.mark().z()), 100.0f);
}

TEST_F(ServerTest, TheGuildHearsWhoComesOnlineAndGoesOffline) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer first(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild() && first.guild(); }));
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));
  input.mutable_guild()->set_invite(names_[bob_]);
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return first.invite().has_value(); }));
  input.mutable_guild()->set_accept(true);
  first.Send(input);
  ASSERT_TRUE(RunUntil([&] { return first.guild()->name() == "Iron Wolves"; }));
  first.Leave();
  const auto heard = [&](const TestPlayer& player, const std::string& news) {
    return std::ranges::find(player.notices(), news) != player.notices().end();
  };
  ASSERT_TRUE(RunUntil([&] {
    return heard(alice, absl::StrCat(names_[bob_], " went offline."));
  }));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  EXPECT_TRUE(RunUntil([&] {
    return heard(alice, absl::StrCat(names_[bob_], " came online."));
  }));
  EXPECT_TRUE(RunUntil([&] {
    return heard(bob,
                 absl::StrCat(names_[alice_], " of your guild is online."));
  }));
}

TEST_F(ServerTest, AFriendIsAddedByNameAndShowsWhereTheyAre) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  auto bob = std::make_unique<TestPlayer>(io_, *client_tls_, server_->port(),
                                          Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.friends() && bob->friends(); }));
  EXPECT_EQ(alice.friends()->friends_size(), 0);
  nanommo::protocol::Input input;
  input.mutable_friends()->set_add(absl::AsciiStrToUpper(names_[bob_]));
  alice.Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice.friends()->friends_size() == 1; }));
  EXPECT_EQ(alice.friends()->friends(0).id(), bob_);
  EXPECT_EQ(alice.friends()->friends(0).name(), names_[bob_]);
  EXPECT_EQ(alice.friends()->friends(0).level(), 1u);
  EXPECT_TRUE(alice.friends()->friends(0).online());
  EXPECT_TRUE(alice.friends()->friends(0).has_land());
  EXPECT_EQ(bob->friends()->friends_size(), 0);

  bob->Leave();
  EXPECT_TRUE(RunUntil([&] { return !alice.friends()->friends(0).online(); }));
  EXPECT_FALSE(alice.friends()->friends(0).has_land());
  const auto heard = [&](const std::string& news) {
    return std::ranges::find(alice.notices(), news) != alice.notices().end();
  };
  EXPECT_TRUE(RunUntil(
      [&] { return heard(absl::StrCat(names_[bob_], " went offline.")); }));
  bob = std::make_unique<TestPlayer>(io_, *client_tls_, server_->port(),
                                     Token(bob_));
  EXPECT_TRUE(RunUntil(
      [&] { return heard(absl::StrCat(names_[bob_], " came online.")); }));
  EXPECT_TRUE(RunUntil([&] { return alice.friends()->friends(0).online(); }));

  input.mutable_friends()->set_remove(names_[bob_]);
  alice.Send(input);
  EXPECT_TRUE(RunUntil([&] { return alice.friends()->friends_size() == 0; }));
}

TEST_F(ServerTest, AFriendsListIsThereAtTheNextLogin) {
  auto alice = std::make_unique<TestPlayer>(io_, *client_tls_, server_->port(),
                                            Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice->friends().has_value(); }));
  nanommo::protocol::Input input;
  input.mutable_friends()->set_add(names_[bob_]);
  alice->Send(input);
  ASSERT_TRUE(RunUntil([&] { return alice->friends()->friends_size() == 1; }));
  EXPECT_FALSE(alice->friends()->friends(0).online());
  alice->Leave();
  ASSERT_TRUE(RunUntil([&] { return LeasedTo(alice_).empty(); }));

  TestPlayer back(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return back.friends().has_value(); }));
  ASSERT_EQ(back.friends()->friends_size(), 1);
  EXPECT_EQ(back.friends()->friends(0).name(), names_[bob_]);
}

TEST_F(ServerTest, RefusesAFriendWhoDoesNotExistAndThePlayerThemself) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.friends().has_value(); }));
  nanommo::protocol::Input nobody;
  nobody.mutable_friends()->set_add("nobody_at_all");
  nanommo::protocol::Input myself;
  myself.mutable_friends()->set_add(names_[alice_]);
  alice.SendTogether({nobody, myself});
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 2; }));
  EXPECT_EQ(alice.notices()[0],
            absl::StrCat("Nobody in ", world_, " is called that."));
  EXPECT_EQ(alice.notices()[1], "You can't add yourself to your friends.");
  EXPECT_EQ(alice.friends()->friends_size(), 0);
}

TEST_F(ServerTest, APlayerWhoLogsInReadsTheLastLinesAndWhispersThatWaited) {
  nanommo::ChatLog log(*redis_, "one");
  nanommo::Server::Services services = Services();
  services.chat_log = &log;
  const std::unique_ptr<nanommo::Server> server = Start(content_, services);
  ASSERT_NE(server, nullptr);
  TestPlayer alice(io_, *client_tls_, server->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild().has_value(); }));
  nanommo::protocol::Input said;
  said.set_say("remember this");
  alice.Send(said);
  ASSERT_TRUE(RunUntil([&] { return !alice.heard().empty(); }));
  nanommo::protocol::Input whisper;
  whisper.mutable_whisper()->set_name(names_[bob_]);
  whisper.mutable_whisper()->set_text("psst");
  alice.Send(whisper);
  ASSERT_TRUE(RunUntil([&] {
    return std::ranges::any_of(alice.heard(), [&](const auto& line) {
      return line.to() == names_[bob_];
    });
  }));
  TestPlayer bob(io_, *client_tls_, server->port(), Token(bob_));
  const auto heard = [&](const std::string& text, bool earlier) {
    return std::ranges::any_of(bob.heard(), [&](const auto& line) {
      return line.text() == text && line.earlier() == earlier &&
             line.name() == names_[alice_];
    });
  };
  EXPECT_TRUE(RunUntil([&] { return heard("remember this", true); }));
  EXPECT_TRUE(RunUntil([&] { return heard("psst", false); }));
  EXPECT_TRUE(
      redis_
          ->Command({"DEL", "chat:" + world_, "chat:" + world_ + ":live",
                     absl::StrCat("whispers:", world_, ":",
                                  absl::AsciiStrToLower(names_[bob_]))})
          .ok());
}

class InstancesTest : public ServerTest {
 protected:
  void SetUp() override {
    ServerTest::SetUp();
    if (IsSkipped() || HasFatalFailure()) {
      return;
    }
    for (Instance* const instance : {&one_, &two_}) {
      const std::string name = instance == &one_ ? "one" : "two";
      instance->log = std::make_unique<nanommo::ChatLog>(*redis_, name);
      nanommo::Server::Services services = Services();
      services.chat_log = instance->log.get();
      instance->server = Start(content_, services);
      instance->redis = nanommo::testing::TestRedis();
      ASSERT_TRUE(instance->server && instance->redis);
      instance->feed = std::make_unique<nanommo::ChatFeed>(
          io_, *instance->redis, world_, name, metrics_,
          [server = instance->server.get()](const nanommo::ChatNews& news) {
            server->Hear(news);
          });
    }
  }

  void TearDown() override {
    if (redis_) {
      std::vector<std::string> del = {"DEL", "chat:" + world_,
                                      "chat:" + world_ + ":live"};
      for (const auto& [id, name] : names_) {
        del.push_back(absl::StrCat("whispers:", world_, ":",
                                   absl::AsciiStrToLower(name)));
      }
      EXPECT_TRUE(redis_->Command(del).ok());
    }
    ServerTest::TearDown();
  }

  std::unique_ptr<TestPlayer> Login(const nanommo::Server& server,
                                    uint32_t id) {
    auto player = std::make_unique<TestPlayer>(io_, *client_tls_, server.port(),
                                               Token(id));
    EXPECT_TRUE(RunUntil([&] { return player->guild().has_value(); }));
    return player;
  }

  int Heard(const TestPlayer& player, const std::string& text) {
    return static_cast<int>(
        std::ranges::count_if(player.heard(), [&](const auto& line) {
          return line.text() == text && !line.earlier() && line.to().empty();
        }));
  }

  struct Instance {
    std::unique_ptr<nanommo::ChatLog> log;
    std::unique_ptr<nanommo::Server> server;
    std::unique_ptr<nanommo::Redis> redis;
    std::unique_ptr<nanommo::ChatFeed> feed;
  };
  Instance one_;
  Instance two_;
};

TEST_F(InstancesTest, AWorldsLineReachesItsOtherInstanceOnce) {
  const auto alice = Login(*one_.server, alice_);
  const auto bob = Login(*two_.server, bob_);
  nanommo::protocol::Input said;
  said.set_say("the gate is open");
  alice->Send(said);
  EXPECT_TRUE(RunUntil([&] { return Heard(*bob, "the gate is open") > 0; }));
  Settle();
  EXPECT_EQ(Heard(*bob, "the gate is open"), 1);
  EXPECT_EQ(Heard(*alice, "the gate is open"), 1);
}

TEST_F(InstancesTest, AGuildsLineReachesItsMembersOnTheOtherInstanceAlone) {
  const uint32_t carol_id = NewAccount();
  const auto alice = Login(*one_.server, alice_);
  auto bob = Login(*one_.server, bob_);
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice->Send(input);
  ASSERT_TRUE(
      RunUntil([&] { return alice->guild()->name() == "Iron Wolves"; }));
  input.mutable_guild()->set_invite(names_[bob_]);
  alice->Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob->invite().has_value(); }));
  input.mutable_guild()->set_accept(true);
  bob->Send(input);
  ASSERT_TRUE(RunUntil([&] { return bob->guild()->name() == "Iron Wolves"; }));
  bob->Leave();
  ASSERT_TRUE(RunUntil([&] { return LeasedTo(bob_).empty(); }));

  const auto there = Login(*two_.server, bob_);
  const auto carol = Login(*two_.server, carol_id);
  input.mutable_guild()->set_say("hold the tower");
  alice->Send(input);
  EXPECT_TRUE(RunUntil([&] { return Heard(*there, "hold the tower") > 0; }));
  Settle();
  EXPECT_EQ(Heard(*there, "hold the tower"), 1);
  EXPECT_EQ(Heard(*carol, "hold the tower"), 0);
  const std::string guild = there->guild()->name();
  EXPECT_EQ(guild, "Iron Wolves");
  EXPECT_TRUE(
      redis_
          ->Command({"EVAL",
                     "for _, key in ipairs(redis.call('KEYS', ARGV[1])) do "
                     "redis.call('DEL', key) end return 0",
                     "0", "chat:" + world_ + ":guild:*"})
          .ok());
}

TEST_F(InstancesTest, AWhisperReachesAPlayerOnTheOtherInstance) {
  const auto alice = Login(*one_.server, alice_);
  const auto bob = Login(*two_.server, bob_);
  nanommo::protocol::Input whisper;
  whisper.mutable_whisper()->set_name(names_[bob_]);
  whisper.mutable_whisper()->set_text("psst");
  alice->Send(whisper);
  EXPECT_TRUE(RunUntil([&] { return Heard(*bob, "psst") > 0; }));
  EXPECT_TRUE(RunUntil([&] {
    return std::ranges::any_of(alice->heard(), [&](const auto& line) {
      return line.text() == "psst" && line.to() == names_[bob_];
    });
  }));
  Settle();
  EXPECT_EQ(Heard(*bob, "psst"), 1);
  EXPECT_TRUE(
      std::ranges::none_of(alice->notices(), [](const std::string& notice) {
        return absl::StrContains(notice, "is offline");
      }));
}

TEST_F(InstancesTest, AMuteHoldsOnTheOtherInstance) {
  one_.server->SetGameMasters({names_[alice_]});
  const auto alice = Login(*one_.server, alice_);
  auto bob = Login(*one_.server, bob_);
  nanommo::protocol::Input input;
  input.mutable_mute()->set_name(names_[bob_]);
  input.mutable_mute()->set_minutes(30);
  alice->Send(input);
  ASSERT_TRUE(RunUntil([&] {
    return std::ranges::any_of(alice->notices(), [](const std::string& notice) {
      return absl::StartsWith(notice, "You've muted");
    });
  }));
  bob->Leave();
  ASSERT_TRUE(RunUntil([&] { return LeasedTo(bob_).empty(); }));

  const auto there = Login(*two_.server, bob_);
  nanommo::protocol::Input said;
  said.set_say("can you hear me");
  there->Send(said);
  EXPECT_TRUE(RunUntil([&] {
    return std::ranges::any_of(there->notices(), [](const std::string& notice) {
      return absl::StartsWith(notice, "You're muted for ");
    });
  }));
  EXPECT_EQ(Heard(*alice, "can you hear me"), 0);
}
