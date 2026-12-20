#include "server/net/server.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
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
#include "server/testing/test_content.h"
#include "server/testing/test_services.h"
#include "server/world/battles.h"
#include "server/world/guilds.h"
#include "server/world/inventory.h"
#include "server/world/walking.h"

namespace {

// The certificates the protocol tests made, with our own authority.
constexpr char kTls[] = NANOMMO_TEST_TLS "/ours/";

// A player, the way the client is one: over TLS, with a token. It keeps the
// last world the server sent, and what the server says in English, with the
// names of the content it's given.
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

  // Whether the last world the server sent has the player in it.
  bool Sees(uint32_t id) const {
    return std::ranges::any_of(world_.players(),
                               [id](const nanommo::protocol::Player& player) {
                                 return player.id() == id;
                               });
  }

  const nanommo::protocol::World& world() const { return world_; }

  /// What the player carries and wears, as the server last sent it.
  const nanommo::protocol::Inventory& bag() const { return bag_; }

  /// The quests the player's on, as the server last sent them, once it has.
  const std::optional<nanommo::protocol::Quests>& quests() const {
    return quests_;
  }

  /// The player's guild, as the server last sent it, once it has.
  const std::optional<nanommo::protocol::Guild>& guild() const {
    return guild_;
  }

  /// The last guild that asked the player to join, once one has.
  const std::optional<nanommo::protocol::GuildInvite>& invite() const {
    return invite_;
  }

  /// The player's trade, as the server last sent it, once it has.
  const std::optional<nanommo::protocol::Trade>& trade() const {
    return trade_;
  }

  /// The player's duel, as the server last sent it, once it has.
  const std::optional<nanommo::protocol::Duel>& duel() const { return duel_; }

  /// Where the server last told the player to go, once it has.
  const std::optional<nanommo::protocol::Move>& move() const { return move_; }

  /// What the server told the player, which nobody said.
  const std::vector<std::string>& notices() const { return notices_; }

  /// What players said that this player heard, oldest first.
  const std::vector<nanommo::protocol::Chat>& heard() const { return heard_; }

  /// What the player saw happen, oldest first.
  const std::vector<nanommo::protocol::Event>& events() const {
    return events_;
  }

  void Send(const nanommo::protocol::Input& input) {
    auto bytes = std::make_shared<const std::string>(nanommo::Frame(input));
    asio::async_write(stream_, asio::buffer(*bytes),
                      [bytes](std::error_code, std::size_t) {});
  }

  // In one write, so that they arrive together.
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

  // Sends the input, and leaves as soon as it's sent, as a client that quits
  // straight after it would, before the server's next tick.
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
    hello_ = nanommo::Frame(hello);
    asio::async_write(stream_, asio::buffer(hello_),
                      [](std::error_code, std::size_t) {});
    Read();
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
            // Chat, the bag and the quests come in worlds of their own, with
            // nobody in them.
            if (!world.ParseFromString(*message)) {
              continue;
            }
            if (world.has_inventory()) {
              bag_ = world.inventory();
            } else if (world.has_guild()) {
              guild_ = world.guild();
            } else if (world.has_invite()) {
              invite_ = world.invite();
            } else if (world.has_quests()) {
              quests_ = world.quests();
            } else if (world.has_trade()) {
              trade_ = world.trade();
            } else if (world.has_duel()) {
              duel_ = world.duel();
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
  std::optional<nanommo::protocol::Quests> quests_;
  std::optional<nanommo::protocol::Guild> guild_;
  std::optional<nanommo::protocol::GuildInvite> invite_;
  std::optional<nanommo::protocol::Trade> trade_;
  std::optional<nanommo::protocol::Duel> duel_;
  std::optional<nanommo::protocol::Move> move_;
  std::vector<std::string> notices_;
  std::vector<nanommo::protocol::Chat> heard_;
  std::vector<nanommo::protocol::Event> events_;
  bool closed_ = false;
};

// Concordia's herald a metre east of where new players start, and Concordia's
// base in Campus Martius, which opens when it's called, as it has no hours.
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

// Where Redis has alice before she goes: by Concordia's herald.
constexpr nanommo::Place kByTheHerald{.x = 1.5f, .z = 0.5f};

int64_t Now() { return absl::ToUnixSeconds(absl::Now()); }

// Where the world has the player, in the last world it sent, from the
// land's middle, in metres.
std::optional<nanommo::Place> PlaceOf(const TestPlayer& player, uint32_t id) {
  for (const nanommo::protocol::Player& seen : player.world().players()) {
    if (seen.id() == id) {
      return nanommo::PlaceOf(nanommo::PositionIn(player.world(), seen));
    }
  }
  return std::nullopt;
}

// A place in metres as Redis keeps it, in whole millimetres.
std::string Millimetres(float metres) {
  return absl::StrCat(nanommo::Coordinate(metres).millimetres());
}

class ServerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    database_ = nanommo::testing::TestDatabase();
    // The servers' own timeouts, since a trade's save that Redis doesn't
    // answer in time is part of what these tests check.
    redis_ = nanommo::testing::TestRedis(nanommo::RedisTimeouts{});
    if (!database_ || !redis_) {
      GTEST_SKIP() << "set NANOMMO_MYSQL_HOST and NANOMMO_REDIS_HOST to test "
                      "the server";
    }
    alice_ = NewAccount();
    bob_ = NewAccount();
    tokens_ = std::make_unique<nanommo::Tokens>(*redis_);
    players_ = std::make_unique<nanommo::Players>(*database_, *redis_);
    guilds_ = std::make_unique<nanommo::Guilds>(*database_, *redis_);
    events_ = std::make_unique<nanommo::Events>(*redis_);
    // Nobody asks it for a story, as the world has no NPCs.
    storyteller_ = std::make_unique<nanommo::Storyteller>(io_, "127.0.0.1");
    server_tls_ = nanommo::ServerTls(absl::StrCat(kTls, "server.crt"),
                                     absl::StrCat(kTls, "server.key"));
    client_tls_ = nanommo::ClientTls(absl::StrCat(kTls, "ca.crt"));
    ASSERT_TRUE(server_tls_.ok() && client_tls_.ok());

    absl::StatusOr<std::unique_ptr<nanommo::Server>> server =
        nanommo::Server::Create(io_, 0, *server_tls_,
                                std::chrono::milliseconds(50), world_, 1,
                                content_, metrics_, *tokens_, *players_,
                                *guilds_, *events_, *storyteller_);
    ASSERT_TRUE(server.ok()) << server.status();
    server_ = *std::move(server);
  }

  void TearDown() override {
    for (const uint32_t id : characters_) {
      const std::string key = absl::StrCat("player:", world_, ":", id);
      // The server saved the player in Redis, for the saver to take to MySQL,
      // and leased them there.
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
      // And an admin's call that opened its Campus Martius.
      EXPECT_TRUE(redis_->Command({"DEL", "campus:" + world_}).ok());
      // And recorded their trades, for the saver.
      for (const nanommo::Redis::Entry& trade : Trades()) {
        EXPECT_TRUE(redis_->Command({"XDEL", "trades", trade.id}).ok());
      }
      // And their kills in a war.
      for (const nanommo::Redis::Entry& kill : WarKills()) {
        EXPECT_TRUE(redis_->Command({"XDEL", "war_kills", kill.id}).ok());
      }
    }
    // Their characters go with them, and their memberships with those, but
    // not the guilds.
    if (database_) {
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

  // A new account, with a character in this world, named after it, whose id
  // it returns.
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

  std::string LeaseKey(uint32_t id) const {
    return absl::StrCat("playing:", world_, ":", id);
  }

  // The instance whose lease the player is on, if any is.
  std::string LeasedTo(uint32_t id) {
    const std::string lease =
        redis_->Command({"GET", LeaseKey(id)}).value_or("");
    return lease.substr(0, lease.rfind(' '));
  }

  // The records of this world's trades, which the server leaves for the
  // saver.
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

  // The kills in this world's wars, which the server leaves for the saver.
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

  // An instance of this world, as its leases name it.
  std::string Instance(const nanommo::Server& server) const {
    return absl::StrCat(world_, "-", server.port());
  }

  // Runs the server and the players until done says so, for five seconds at
  // most, or as long as it's given, for what shouldn't happen.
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
  // Gives the server a moment to take what the players have sent, before the
  // test changes something it would take it differently after.
  void Settle() {
    RunUntil([] { return false; }, std::chrono::milliseconds(300));
  }

  // Another instance of this world, with the content, which with battles is
  // its Campus Martius.
  std::unique_ptr<nanommo::Server> Start(const nanommo::Content& content,
                                         nanommo::Battles* battles = nullptr) {
    absl::StatusOr<std::unique_ptr<nanommo::Server>> server =
        nanommo::Server::Create(io_, 0, *server_tls_,
                                std::chrono::milliseconds(50), world_, 1,
                                content, metrics_, *tokens_, *players_,
                                *guilds_, *events_, *storyteller_, battles);
    EXPECT_TRUE(server.ok()) << server.status();
    return server.ok() ? *std::move(server) : nullptr;
  }

  // The player, sworn to Concordia, as Redis has them, in the Meadows.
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

  // alice, sworn to Concordia, plays by the world's herald, its first NPC, and
  // goes with them to the campus, open until `closes` as Consul tells the
  // world. Returns her once there and let go by the world.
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

  // First, so that it's destroyed last, as the server's sockets and timers
  // need it while they close.
  asio::io_context io_;
  std::unique_ptr<nanommo::Database> database_;
  std::unique_ptr<nanommo::Redis> redis_;
  std::vector<uint32_t> accounts_;
  std::vector<uint32_t> characters_;
  std::map<uint32_t, std::string> names_;
  uint32_t alice_ = 0;
  uint32_t bob_ = 0;
  std::unique_ptr<nanommo::Tokens> tokens_;
  std::unique_ptr<nanommo::Players> players_;
  std::unique_ptr<nanommo::Guilds> guilds_;
  std::unique_ptr<nanommo::Events> events_;
  std::unique_ptr<nanommo::Storyteller> storyteller_;
  const std::string world_ = nanommo::testing::TestName();
  // No items, monsters or NPCs: nothing in the world but the players.
  const nanommo::Content content_{};
  nanommo::Metrics metrics_;
  absl::StatusOr<asio::ssl::context> server_tls_;
  absl::StatusOr<asio::ssl::context> client_tls_;
  std::unique_ptr<nanommo::Server> server_;
  // Players who've left an instance for another, until the test's over, as
  // the io's handlers may still be waiting on their sockets.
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

  // Nobody named her a game master, so the server drops both without a
  // word, and she stays where she is.
  alice.SendTogether({teleport, vanish});
  Settle();

  // Named one, she's put there, and nobody sees her. The line about it is
  // the first she hears, so neither before it was answered.
  server_->SetGameMasters({names_[alice_]});
  alice.Send(teleport);
  EXPECT_TRUE(RunUntil(there));
  alice.Send(vanish);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices(),
            std::vector<std::string>{"Nobody can see you now."});

  // Not into the sea, where nobody can stand.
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

  // She's told she's a game master, whom nothing hurts, and he isn't.
  EXPECT_TRUE(alice.world().game_master().invincible());
  EXPECT_FALSE(alice.world().game_master().invisible());
  EXPECT_FALSE(bob.world().has_game_master());

  // Hidden, she's gone from his world, and he's still in hers.
  nanommo::protocol::Input vanish;
  vanish.set_vanish(true);
  alice.Send(vanish);
  EXPECT_TRUE(RunUntil([&] { return !bob.Sees(alice_); }));
  EXPECT_TRUE(
      RunUntil([&] { return alice.world().game_master().invisible(); }));
  EXPECT_TRUE(alice.Sees(bob_));

  // His /invincible goes nowhere, and hers lets her be hurt again.
  nanommo::protocol::Input shield;
  shield.set_invincible(true);
  bob.Send(shield);
  Settle();
  alice.Send(shield);
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 2; }));
  EXPECT_EQ(alice.notices().back(), "You can be hurt again.");
  EXPECT_TRUE(
      RunUntil([&] { return !alice.world().game_master().invincible(); }));

  // Seen again, she's back in his world.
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

TEST_F(ServerTest, HandsItsPlayersOverToTheNextInstance) {
  // The world's next instance, in this process, on a port of its own.
  absl::StatusOr<std::unique_ptr<nanommo::Server>> next =
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1,
                              content_, metrics_, *tokens_, *players_, *guilds_,
                              *events_, *storyteller_);
  ASSERT_TRUE(next.ok()) << next.status();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  EXPECT_EQ(LeasedTo(alice_), Instance(*server_));

  // Her lease goes to the next instance before she's told to move there.
  EXPECT_EQ(server_->HandOver("localhost", (*next)->port()), 1);
  EXPECT_EQ(LeasedTo(alice_), Instance(**next));
  ASSERT_TRUE(RunUntil([&] { return alice.move().has_value(); }));
  const nanommo::protocol::Move move = *alice.move();
  EXPECT_EQ(move.port(), (*next)->port());

  // With the move's token, alice plays on in the next instance, and the one
  // before has nobody left once she leaves it, and leaves her lease alone.
  TestPlayer moved(io_, *client_tls_, static_cast<uint16_t>(move.port()),
                   move.token());
  EXPECT_TRUE(RunUntil([&] { return moved.Sees(alice_); }));
  alice.Leave();
  EXPECT_TRUE(RunUntil([&] { return server_->players() == 0; }));
  EXPECT_EQ(LeasedTo(alice_), Instance(**next));
}

TEST_F(ServerTest, CampusMartiusOpensWhenAnAdminCallsIt) {
  // The world's Campus Martius, whose content has no hours, so it opens only
  // when it's called.
  nanommo::Battles battles(*redis_);
  absl::StatusOr<std::unique_ptr<nanommo::Server>> campus =
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1,
                              content_, metrics_, *tokens_, *players_, *guilds_,
                              *events_, *storyteller_, &battles);
  ASSERT_TRUE(campus.ok()) << campus.status();
  EXPECT_EQ((*campus)->closes(), 0);

  // Called for ten minutes, it says so within a second, and the world doesn't.
  const int64_t closes = absl::ToUnixSeconds(absl::Now()) + 600;
  ASSERT_TRUE(battles.Call(world_, closes).ok());
  EXPECT_TRUE(RunUntil([&] { return (*campus)->closes() == closes; }));
  EXPECT_EQ(server_->closes(), 0);

  // Once the call's over, it's closed again.
  ASSERT_TRUE(battles.Call(world_, closes - 601).ok());
  EXPECT_TRUE(RunUntil([&] { return (*campus)->closes() == 0; }));
}

TEST_F(ServerTest, CampusMartiusOpensWhenAGameMasterCallsIt) {
  nanommo::Battles battles(*redis_);
  const std::unique_ptr<nanommo::Server> campus = Start(content_, &battles);
  ASSERT_NE(campus, nullptr);
  server_->SetCaller(&battles);
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  nanommo::protocol::Input battle;
  battle.set_battle(10);

  // From a player who isn't a game master, it goes without a word, and the
  // first she hears is the answer to the one after.
  alice.Send(battle);
  Settle();
  server_->SetGameMasters({names_[alice_]});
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

  // From a player, it goes without a word.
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

  // From a player, it goes without a word.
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

  // She's at Concordia's base in Campus Martius, which has her lease, and
  // ten minutes left.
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

  // The call's over: she hears it's closed, and goes back to the world.
  ASSERT_TRUE(battles.Call(world_, Now() - 1).ok());
  ASSERT_TRUE(RunUntil([&] { return alice->move().has_value(); }));
  EXPECT_EQ(alice->notices().back(), "Campus Martius has closed.");
  EXPECT_EQ(alice->move()->port(), world->port());
  EXPECT_EQ(LeasedTo(alice_), Instance(*world));

  // By the herald, where she came from.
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
  // Concordia's base and Fortuna's, a metre apart, and a sword in each hand,
  // which Space swings. alice is sworn to Concordia, and bob to Fortuna, with
  // ten health, which her first blow takes.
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

  // She picks him and swings, and her blow kills him, which both hear, and
  // which counts for Concordia.
  nanommo::protocol::Input swing;
  swing.set_attack(true);
  swing.set_target_player(bob_);
  alice.Send(swing);
  const std::string killed =
      absl::StrCat(names_[alice_], " killed ", names_[bob_], ".");
  ASSERT_TRUE(RunUntil([&] {
    return !bob.notices().empty() && bob.notices().back() == killed &&
           !alice.notices().empty() && alice.notices().back() == killed;
  }));
  ASSERT_TRUE(RunUntil([&] { return bob.world().battle().kills_size() == 1; }));
  EXPECT_EQ(bob.world().battle().kills().at(1), 1u);

  // As it closes, both hear Concordia was ahead, on the kill's score, and
  // go back to the world.
  ASSERT_TRUE(battles.Call(world_, Now() - 1).ok());
  ASSERT_TRUE(RunUntil(
      [&] { return alice.move().has_value() && bob.move().has_value(); }));
  const std::string closed =
      "Campus Martius has closed, with Concordia ahead, on a score of 1.";
  EXPECT_EQ(alice.notices().back(), closed);
  EXPECT_EQ(bob.notices().back(), closed);

  // Opened again, the factions start from no kills.
  ASSERT_TRUE(battles.Call(world_, Now() + 600).ok());
  ASSERT_TRUE(RunUntil([&] { return campus->closes() > 0; }));
  const uint32_t carol = NewAccount();
  ASSERT_TRUE(players_->Save(world_, {{carol, {.faction = 2}}}).ok());
  TestPlayer later(io_, *client_tls_, campus->port(), Token(carol), content);
  ASSERT_TRUE(RunUntil([&] { return later.world().battle().left() > 0; }));
  EXPECT_EQ(later.world().battle().kills_size(), 0);
}

// Concordia's base and Fortuna's, a metre either side of the field's middle,
// where a warden of 20 health holds the Eagle, for a guardian of 30 to hold
// it for whichever faction takes it, and a sword in each hand.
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

// The boss the player's world has fighting for the faction, if it has one.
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

  // As it opens, the Eagle's warden holds it, for no faction.
  const uint32_t warden = BossOf(alice, 0)->id();
  EXPECT_EQ(alice.world().battle().points_size(), 0);

  // She picks it and swings, and her blows take it for Concordia, which the
  // worlds say, and she hears.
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

  // Once the warden's lain five seconds, Concordia's guardian holds it, by an
  // id of its own.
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

  // It closes, and opens again: the Eagle's warden is back, and nobody holds
  // it.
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

// The standards' bases, and in place of the Eagle, a tower of Fortuna's of
// 20 health, a metre past its base, and three from Concordia's.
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

  // As it opens, Fortuna's tower stands, and nobody's scored.
  EXPECT_EQ(alice.world().battle().towers().at(2), 1u);
  EXPECT_EQ(alice.world().battle().score_size(), 0);

  // She picks it and swings, and her blows take it, Fortuna's last, which
  // she hears, for a tower and a base broken.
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

  // As it closes, she hears Concordia was ahead on it, and goes back.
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

  // Redis has her by the herald, where she came from, and not in the field.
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

  // She logs out there, and her next login finds her by the herald, at once.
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

  // Closed, she stays.
  alice.Send(march);
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 1; }));
  EXPECT_EQ(alice.notices().back(), "Campus Martius is closed.");

  // As it opens, for ten minutes, she hears, as she's sworn.
  world->SetCampus(nanommo::CampusListing{
      .host = "localhost", .port = 7779, .closes = Now() + 600});
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 2; }));
  EXPECT_EQ(alice.notices().back(),
            "Campus Martius is open for 10 minutes. Each faction's herald in "
            "the Meadows sends its own there.");

  // With under a minute left, she stays too.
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

  // bob, sworn to none, by the herald, isn't sent.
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

  // Nor does Campus Martius take him, with a token of his own, and his lease
  // goes again.
  TestPlayer straight(io_, *client_tls_, campus->port(), Token(bob_), content);
  EXPECT_TRUE(RunUntil([&] { return straight.closed(); }));
  EXPECT_EQ(campus->players(), 0);
  EXPECT_EQ(LeasedTo(bob_), "");
}

TEST_F(ServerTest, ACharacterPlaysOnOneInstanceAtATime) {
  // The world's second instance, which shares its Redis.
  absl::StatusOr<std::unique_ptr<nanommo::Server>> second =
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1,
                              content_, metrics_, *tokens_, *players_, *guilds_,
                              *events_, *storyteller_);
  ASSERT_TRUE(second.ok()) << second.status();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  // With a token of her own, she can't play on the second as well, as the
  // first has her lease.
  TestPlayer again(io_, *client_tls_, (*second)->port(), Token(alice_));
  EXPECT_TRUE(RunUntil([&] { return again.closed(); }));
  EXPECT_EQ((*second)->players(), 0);
  EXPECT_EQ(server_->players(), 1);
  EXPECT_EQ(LeasedTo(alice_), Instance(*server_));
}

TEST_F(ServerTest, ACharacterPlaysOnAnotherInstanceOnceItLeavesTheFirst) {
  absl::StatusOr<std::unique_ptr<nanommo::Server>> second =
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1,
                              content_, metrics_, *tokens_, *players_, *guilds_,
                              *events_, *storyteller_);
  ASSERT_TRUE(second.ok()) << second.status();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));
  alice.Leave();
  ASSERT_TRUE(RunUntil([&] { return server_->players() == 0; }));

  // Her lease went as she left, so the second takes her at once, and not ten
  // seconds later, once it would have run out.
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

TEST_F(ServerTest, AnInstanceDropsAPlayerWhoseLeaseItsLost) {
  // Each joins with the kit: a sword in hand, and three potions.
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  std::vector<std::unique_ptr<nanommo::Server>> instances;
  for (int i = 0; i < 2; ++i) {
    absl::StatusOr<std::unique_ptr<nanommo::Server>> instance =
        nanommo::Server::Create(io_, 0, *server_tls_,
                                std::chrono::milliseconds(50), world_, 1, gear,
                                metrics_, *tokens_, *players_, *guilds_,
                                *events_, *storyteller_);
    ASSERT_TRUE(instance.ok()) << instance.status();
    instances.push_back(*std::move(instance));
  }
  nanommo::Server& first = *instances[0];
  nanommo::Server& second = *instances[1];
  TestPlayer alice(io_, *client_tls_, first.port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.bag().revision() > 0; }));

  // The first stalls for longer than a lease, which runs out, and the second
  // takes her, with a higher fencing number.
  ASSERT_TRUE(redis_->Command({"DEL", LeaseKey(alice_)}).ok());
  TestPlayer again(io_, *client_tls_, second.port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return again.bag().revision() > 0; }));
  EXPECT_EQ(LeasedTo(alice_), Instance(second));

  // On the first, she puts her sword in her bag, which it can't save over
  // what the second saves, so it drops her.
  nanommo::protocol::Input stow;
  nanommo::protocol::ItemMove* sword = stow.mutable_item()->mutable_move();
  *sword->mutable_from() = nanommo::Worn(nanommo::items::SLOT_MAIN_HAND);
  *sword->mutable_to() = nanommo::InBag(1);
  alice.Send(stow);
  ASSERT_TRUE(RunUntil([&] { return alice.closed(); }));
  EXPECT_EQ(first.players(), 0);
  EXPECT_EQ(second.players(), 1);
  EXPECT_EQ(LeasedTo(alice_), Instance(second));
  // Which the metrics count.
  EXPECT_TRUE(absl::StrContains(
      prometheus::TextSerializer().Serialize(metrics_.registry()->Collect()),
      "nanommo_players_dropped_total{why=\"lease\"} 1\n"));

  // Redis has her sword in her hand, as the second has it.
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
  // Alice left the game standing in the Meadows' gate to the Crypt.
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

  // She comes back in it, and goes through, into the Crypt, while what's kept
  // of her is outside it.
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.world().land() == kCrypt; }));
  const nanommo::Place outside = nanommo::Arrival(nanommo::Twin(gate), 0.0f);
  const absl::StatusOr<std::vector<std::vector<std::string>>> kept =
      redis_->Pipeline({{"HMGET", key, "land", "x_mm", "z_mm"}});
  ASSERT_TRUE(kept.ok()) << kept.status();
  EXPECT_EQ(kept->front(),
            (std::vector<std::string>{"Meadows", Millimetres(outside.x),
                                      Millimetres(outside.z)}));

  // So when she plays again, she's in the Meadows, out of the gate.
  alice.Leave();
  ASSERT_TRUE(RunUntil([&] { return server_->players() == 0; }));
  TestPlayer later(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return later.Sees(alice_); }));
  EXPECT_EQ(later.world().land(), 0);
  // To the centimetre, as the world sends it.
  const std::optional<nanommo::Place> there = PlaceOf(later, alice_);
  ASSERT_TRUE(there.has_value());
  EXPECT_NEAR(there->x, outside.x, 0.005f);
  EXPECT_NEAR(there->z, outside.z, 0.005f);
}

TEST_F(ServerTest, SendsEachPlayerTheirBagAsItChanges) {
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> armed =
      nanommo::Server::Create(
          io_, 0, *server_tls_, std::chrono::milliseconds(50), world_, 1, gear,
          metrics_, *tokens_, *players_, *guilds_, *events_, *storyteller_);
  ASSERT_TRUE(armed.ok()) << armed.status();
  TestPlayer alice(io_, *client_tls_, (*armed)->port(), Token(alice_));

  // She joins with the kit: the sword in hand, and three potions.
  ASSERT_TRUE(RunUntil([&] { return alice.bag().revision() > 0; }));
  EXPECT_EQ(alice.bag().worn().at(nanommo::items::SLOT_MAIN_HAND).item(), 1u);
  EXPECT_EQ(alice.bag().bag().at(0).count(), 3u);

  // She moves two of the potions to another slot, and the bag comes again.
  nanommo::protocol::Input move;
  nanommo::protocol::ItemMove* potions = move.mutable_item()->mutable_move();
  *potions->mutable_from() = nanommo::InBag(0);
  *potions->mutable_to() = nanommo::InBag(4);
  potions->set_count(2);
  alice.Send(move);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().bag().contains(4); }));
  EXPECT_EQ(alice.bag().bag().at(4).count(), 2u);
  EXPECT_EQ(alice.bag().bag().at(0).count(), 1u);

  // What she can't do comes back as a line from nobody.
  nanommo::protocol::Input drink;
  drink.mutable_item()->set_use(4);
  alice.Send(drink);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "You're at full health already.");

  // And Redis has the bag she has.
  const absl::StatusOr<std::vector<std::vector<std::string>>> kept =
      redis_->Pipeline(
          {{"HGET", absl::StrCat("player:", world_, ":", alice_), "items"}});
  ASSERT_TRUE(kept.ok()) << kept.status();
  nanommo::protocol::Inventory saved;
  ASSERT_TRUE(saved.ParseFromString(kept->front().front()));
  EXPECT_EQ(saved.revision(), alice.bag().revision());
}

TEST_F(ServerTest, APlayerMakesWhatARecipeMakes) {
  // Two potions make a cap, in a second.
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
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1, content,
                              metrics_, *tokens_, *players_, *guilds_, *events_,
                              *storyteller_);
  ASSERT_TRUE(crafty.ok()) << crafty.status();
  TestPlayer alice(io_, *client_tls_, (*crafty)->port(), Token(alice_),
                   content);
  ASSERT_TRUE(RunUntil([&] { return alice.bag().revision() > 0; }));

  // What she can't make comes back as a line from nobody.
  nanommo::protocol::Input none;
  none.mutable_craft()->set_start(9);
  alice.Send(none);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "There's no such recipe.");

  // Her world says how far the cap's got, and once it's made, it's in her
  // bag, with one potion left, and Redis has the bag she has.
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
  // A guard where new players start, who asks for bones.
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
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1, content,
                              metrics_, *tokens_, *players_, *guilds_, *events_,
                              *storyteller_);
  ASSERT_TRUE(guarded.ok()) << guarded.status();
  TestPlayer alice(io_, *client_tls_, (*guarded)->port(), Token(alice_),
                   content);

  // Her quests come as she joins, on none.
  ASSERT_TRUE(RunUntil([&] { return alice.quests().has_value(); }));
  EXPECT_TRUE(alice.quests()->on().empty());

  // She takes the guard's, and they come again.
  nanommo::protocol::Input take;
  take.mutable_take()->set_npc(1);
  take.mutable_take()->set_quest(1);
  alice.Send(take);
  ASSERT_TRUE(RunUntil([&] { return alice.quests()->on().contains(1); }));
  EXPECT_EQ(alice.quests()->on().at(1), 0u);

  // What she can't do comes back as a line from nobody.
  alice.Send(take);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "You're on Bones already.");
}

TEST_F(ServerTest, OthersSeeYourFactionWhichStaysWithYou) {
  // Concordia's herald where new players start.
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
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1, content,
                              metrics_, *tokens_, *players_, *guilds_, *events_,
                              *storyteller_);
  ASSERT_TRUE(heralded.ok()) << heralded.status();
  const uint16_t port = (*heralded)->port();
  TestPlayer bob(io_, *client_tls_, port, Token(bob_), content);
  // What bob sees of alice's faction, in the world sent in full once a
  // second, with her name.
  const auto sworn = [&](uint32_t faction) {
    return std::ranges::any_of(
        bob.world().players(), [&](const nanommo::protocol::Player& player) {
          return player.id() == alice_ && !player.name().empty() &&
                 player.faction() == faction;
        });
  };
  TestPlayer alice(io_, *client_tls_, port, Token(alice_), content);
  ASSERT_TRUE(RunUntil([&] { return sworn(0); }));

  // alice swears to it, a metre from its herald, the world's first NPC.
  nanommo::protocol::Input enlist;
  enlist.set_enlist(1);
  alice.Send(enlist);
  ASSERT_TRUE(RunUntil([&] { return !alice.notices().empty(); }));
  EXPECT_EQ(alice.notices().back(), "You've joined Concordia.");
  EXPECT_TRUE(RunUntil([&] { return sworn(1); }));

  alice.Send(enlist);
  ASSERT_TRUE(RunUntil([&] { return alice.notices().size() == 2; }));
  EXPECT_EQ(alice.notices().back(), "You're sworn to Concordia already.");

  // Saved as she left, she comes back sworn.
  alice.Leave();
  ASSERT_TRUE(RunUntil([&] { return !bob.Sees(alice_); }));
  TestPlayer back(io_, *client_tls_, port, Token(alice_), content);
  EXPECT_TRUE(RunUntil([&] { return sworn(1); }));
}

TEST_F(ServerTest, ShowsEachHitToThePlayersNearIt) {
  // A skeleton a step from where new players start, and a sword for each.
  nanommo::Content content{.items = nanommo::testing::Sword(),
                           .skills = nanommo::testing::WithStrike({})};
  content.monsters.kinds[1] = nanommo::testing::Skeleton();
  nanommo::monsters::Spawn spawn;
  spawn.set_kind(1);
  spawn.set_land("Meadows");
  spawn.set_x(1.0f);
  content.monsters.spawns.push_back(spawn);
  absl::StatusOr<std::unique_ptr<nanommo::Server>> haunted =
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1, content,
                              metrics_, *tokens_, *players_, *guilds_, *events_,
                              *storyteller_);
  ASSERT_TRUE(haunted.ok()) << haunted.status();
  TestPlayer alice(io_, *client_tls_, (*haunted)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*haunted)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));

  // alice swings, and bob, beside her, sees her hit land.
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
  // Alice gets it too, though her events can come a moment after bob's.
  EXPECT_TRUE(RunUntil([&] { return hit(alice) != alice.events().end(); }));
}

TEST_F(ServerTest, FoundsAGuildFromTheGame) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  // Each hears they're in no guild as they join.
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
  ASSERT_TRUE(RunUntil([&] { return alice.guild()->name() == "Iron Wolves"; }));
  EXPECT_EQ(alice.guild()->rank(), nanommo::protocol::RANK_LEADER);

  found.mutable_guild()->set_create("iron wolves");
  bob.Send(found);
  ASSERT_TRUE(RunUntil([&] { return !bob.notices().empty(); }));
  EXPECT_EQ(
      bob.notices().back(),
      absl::StrCat("There's a guild called that in ", world_, " already."));
  EXPECT_EQ(bob.guild()->name(), "");
}

TEST_F(ServerTest, OthersSeeTheGuildWithYourName) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return bob.Sees(alice_); }));

  nanommo::protocol::Input found;
  found.mutable_guild()->set_create("Iron Wolves");
  alice.Send(found);
  // It comes with her name, in the world sent in full once a second.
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

  // By their name, whatever its case.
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
  // Carol hears the world's line alice says after, and not the guild's
  // before it, over the same connection.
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

  // Bob goes, and alice's roster shows him offline.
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
  // Each joins with the kit: a sword in hand, and three potions.
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> market =
      nanommo::Server::Create(
          io_, 0, *server_tls_, std::chrono::milliseconds(50), world_, 1, gear,
          metrics_, *tokens_, *players_, *guilds_, *events_, *storyteller_);
  ASSERT_TRUE(market.ok()) << market.status();
  TestPlayer alice(io_, *client_tls_, (*market)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*market)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil(
      [&] { return alice.bag().revision() > 0 && bob.bag().revision() > 0; }));

  // Alice asks bob, by his name, and he asks her back.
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

  // She offers her potions, and he sees them.
  nanommo::protocol::Input offer;
  offer.mutable_trade()->mutable_offer()->add_bag(0);
  alice.Send(offer);
  ASSERT_TRUE(RunUntil([&] {
    return bob.trade()->theirs().bag().contains(0) &&
           alice.trade()->yours().bag().contains(0);
  }));
  EXPECT_EQ(bob.trade()->theirs().bag().at(0).count(), 3u);

  // Once both are ready, for the offers they've seen, the potions go across,
  // and it's over for both.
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
  // Each joins with the kit: a sword in hand, and three potions.
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> market =
      nanommo::Server::Create(
          io_, 0, *server_tls_, std::chrono::milliseconds(50), world_, 1, gear,
          metrics_, *tokens_, *players_, *guilds_, *events_, *storyteller_);
  ASSERT_TRUE(market.ok()) << market.status();
  TestPlayer alice(io_, *client_tls_, (*market)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*market)->port(), Token(bob_));
  // The swords in a bag, and worn.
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

  // Alice puts her sword in her bag, and they open a trade.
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

  // She offers it, and once bob's ready for it, she's ready too, and gone
  // before the next tick.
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
  // The trade's on record, with her sword's serial, as she gave it.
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

  // Bob has her sword, and she comes back without it.
  TestPlayer back(io_, *client_tls_, (*market)->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return back.bag().revision() > 0; }));
  EXPECT_EQ(swords(back.bag()) + swords(bob.bag()), 2);
}

TEST_F(ServerTest, ATradeRedisCantTakeIsCalledOff) {
  // Each joins with the kit: a sword in hand, and three potions.
  const nanommo::Content gear{.items = nanommo::testing::Gear()};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> market =
      nanommo::Server::Create(
          io_, 0, *server_tls_, std::chrono::milliseconds(50), world_, 1, gear,
          metrics_, *tokens_, *players_, *guilds_, *events_, *storyteller_);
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

  // Redis hangs, so the trade's save times out, as alice is ready too, and
  // gone, before Redis is back.
  ASSERT_TRUE(redis_->Command({"CLIENT", "PAUSE", "600", "WRITE"}).ok());
  ready.mutable_trade()->set_revision(alice.trade()->revision());
  alice.SendAndLeave(ready);
  // Neither keeps the trade: bob goes too, unsaved.
  ASSERT_TRUE(
      RunUntil([&] { return (*market)->players() == 0 && bob.closed(); }));
  EXPECT_TRUE(absl::StrContains(
      prometheus::TextSerializer().Serialize(metrics_.registry()->Collect()),
      "nanommo_players_dropped_total{why=\"trade\"} 2\n"));

  // Once Redis is back and asked again, they return as it has them. Redis ran
  // the trade script the world sent before giving up, which gives both bags
  // after the trade, and the sword is in one bag, not two as in a dupe.
  std::this_thread::sleep_for(std::chrono::milliseconds(1500));
  TestPlayer alice_back(io_, *client_tls_, (*market)->port(), Token(alice_));
  TestPlayer bob_back(io_, *client_tls_, (*market)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] {
    return alice_back.bag().revision() > 0 && bob_back.bag().revision() > 0;
  }));
  EXPECT_EQ(swords(alice_back.bag()) + swords(bob_back.bag()), 2);
}

TEST_F(ServerTest, TwoPlayersDuel) {
  // Each joins with a sword in hand, which Space swings.
  const nanommo::Content swords{.items = nanommo::testing::Sword(),
                                .skills = nanommo::testing::WithStrike({})};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> arena =
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1, swords,
                              metrics_, *tokens_, *players_, *guilds_, *events_,
                              *storyteller_);
  ASSERT_TRUE(arena.ok()) << arena.status();
  TestPlayer alice(io_, *client_tls_, (*arena)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*arena)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));
  const auto in = [](const TestPlayer& player,
                     nanommo::protocol::DuelState state) {
    return player.duel() && player.duel()->state() == state;
  };

  // Alice asks bob, by his name, and he says yes.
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

  // Both hear it count down, and start.
  ASSERT_TRUE(
      RunUntil([&] { return in(alice, nanommo::protocol::DUEL_COUNTDOWN); }));
  EXPECT_LE(alice.duel()->countdown(), 3000u);
  ASSERT_TRUE(RunUntil([&] {
    return in(alice, nanommo::protocol::DUEL_FIGHTING) &&
           in(bob, nanommo::protocol::DUEL_FIGHTING);
  }));
  EXPECT_EQ(alice.duel()->opponent_id(), bob_);

  // She picks him and swings, and he sees her blow land on him.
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

  // He yields, and she's won it.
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

  // She asks again, and leaves, which calls it off.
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
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1,
                              content_, metrics_, *tokens_, *players_, *guilds_,
                              *events_, *storyteller_);
  ASSERT_TRUE(next.ok()) << next.status();
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(bob_) && bob.Sees(alice_); }));
  nanommo::protocol::Input ask;
  ask.mutable_duel()->set_ask(names_[bob_]);
  alice.Send(ask);
  ASSERT_TRUE(RunUntil([&] { return bob.duel().has_value(); }));

  // The next instance has none of this one's duels, so both hear it's off
  // before they're told to move.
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
  // A dagger, whose blow lands a tick after it's swung, so that the test
  // knows where bob is as it does.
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
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1, daggers,
                              metrics_, *tokens_, *players_, *guilds_, *events_,
                              *storyteller_);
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
  // How far apart they are in alice's newest world, and whether she's using
  // a skill in it, and how many of her blows have landed on bob.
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

  // Bob runs off west, where there's no gate, and once her newest world has him
  // past the dagger's reach she swings, saying her client drew him 150 ms
  // before, in reach. Her blow lands though he's further off still.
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

  // After that swing she swings again, saying her client drew him a second
  // before, beside her. The server goes back 200 ms at most, out of reach, and
  // she runs after him as fast as he runs, which keeps her blow from landing.
  ASSERT_TRUE(RunUntil([&] { return !swinging() && apart() > 3.0f; }));
  swing.set_sequence(3);
  swing.set_drawn(alice.world().sent() - 1'000'000);
  alice.Send(swing);
  const int64_t from = alice.world().sent();
  ASSERT_TRUE(RunUntil([&] { return alice.world().sent() - from >= 500'000; }));
  EXPECT_EQ(landed(), 1);
}

TEST_F(ServerTest, GuildsGoToWarAndTheirPlayersKillEachOther) {
  // Each joins with a sword in hand, which Space swings, and bob with ten
  // health, which her first blow takes.
  ASSERT_TRUE(players_->Save(world_, {{bob_, {.health = 10}}}).ok());
  const nanommo::Content swords{.items = nanommo::testing::Sword(),
                                .skills = nanommo::testing::WithStrike({})};
  absl::StatusOr<std::unique_ptr<nanommo::Server>> arena =
      nanommo::Server::Create(io_, 0, *server_tls_,
                              std::chrono::milliseconds(50), world_, 1, swords,
                              metrics_, *tokens_, *players_, *guilds_, *events_,
                              *storyteller_);
  ASSERT_TRUE(arena.ok()) << arena.status();
  TestPlayer alice(io_, *client_tls_, (*arena)->port(), Token(alice_));
  TestPlayer bob(io_, *client_tls_, (*arena)->port(), Token(bob_));
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild() && bob.guild() && alice.Sees(bob_) && bob.Sees(alice_);
  }));
  // Each leads a guild of their own.
  nanommo::protocol::Input input;
  input.mutable_guild()->set_create("Iron Wolves");
  alice.Send(input);
  input.mutable_guild()->set_create("Stone Bears");
  bob.Send(input);
  ASSERT_TRUE(RunUntil([&] {
    return alice.guild()->name() == "Iron Wolves" &&
           bob.guild()->name() == "Stone Bears";
  }));

  // Alice asks Stone Bears to war, which bob hears in his guild's chat, and
  // he asks back, which is a yes.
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

  // She picks him and swings, and her blow kills him, which both guilds hear.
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
  // Which the metrics count, as it goes to the saver.
  EXPECT_TRUE(absl::StrContains(
      prometheus::TextSerializer().Serialize(metrics_.registry()->Collect()),
      "nanommo_war_kills_total 1\n"));

  // The kill goes into Redis with the save, for the saver, which adds it to
  // the war's score in MySQL. Both see the score as the world next reads it,
  // within five seconds.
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
  ASSERT_TRUE(players_->Flush().ok());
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

  // The two go to war on another instance, as during a handover, and this
  // one has it once it next reads the wars, within five seconds.
  ASSERT_TRUE(guilds_->AskToWar(world_, alice_, "Stone Bears").ok());
  const absl::StatusOr<nanommo::War> war =
      guilds_->AskToWar(world_, bob_, "Iron Wolves");
  ASSERT_TRUE(war.ok()) << war.status();
  const auto at_war = [&] {
    return alice.guild()->war().enemy() == "Stone Bears" &&
           bob.guild()->war().enemy() == "Iron Wolves";
  };
  ASSERT_TRUE(RunUntil(at_war) || RunUntil(at_war));

  // Its time is up, and both hear it's over, as it is.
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
}

TEST_F(ServerTest, AppliesNumberedInputsOneATickInOrder) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  // Three at once, as a network that held them back would let them through.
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
  // Each tick took one, so the worlds in between said 1 and 2.
  EXPECT_TRUE(seen.contains(1) && seen.contains(2));
}

TEST_F(ServerTest, DrainsAQueueABurstLeftFull) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  // Three at once, and then one each world, as a client keeps up after a slow
  // frame: two wait behind each new one, until the queue drains them.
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
    // Level: the world applied the newest we'd sent before it.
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

  // One each world for two seconds: each is applied, and none is dropped.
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

  // Three running inputs each world, for two seconds, where the client sends
  // one a tick: the server still applies one a tick.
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
  // It ran, and no faster than running.
  EXPECT_GT(speed, nanommo::kRunSpeed * 0.5);
  EXPECT_LE(speed, nanommo::kRunSpeed * 1.05);
}

TEST_F(ServerTest, CatchesUpWithAClientItFellBehind) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.Sees(alice_); }));

  // Five held back and let through together: the server skips the oldest
  // while more than three wait, and is level again in four ticks.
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
  // A world without names, as most are: names come once a second.
  ASSERT_TRUE(RunUntil([&] {
    return alice.Sees(bob_) && alice.world().players(0).name().empty();
  }));

  // Both stand still, and alice says she has that world whole.
  nanommo::protocol::Input input;
  input.set_seen(alice.world().sent());
  alice.Send(input);
  // Then bob comes to her by his id alone.
  EXPECT_TRUE(RunUntil([&] {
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
  // Players start in the middle of the first land, the Meadows.
  EXPECT_EQ(line.mark().land(), 0u);
  EXPECT_LT(std::abs(line.mark().x()), 100.0f);
  EXPECT_LT(std::abs(line.mark().z()), 100.0f);
}

TEST_F(ServerTest, TheGuildHearsWhoComesOnlineAndGoesOffline) {
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  // Bob's first connection stays to the end of the test after he leaves, since
  // its read waits on the io_context until the close ends it.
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

TEST_F(ServerTest, APlayerWhoLogsInReadsTheLastLinesAndWhispersThatWaited) {
  nanommo::ChatLog log(*redis_);
  server_->SetChatLog(&log);
  TestPlayer alice(io_, *client_tls_, server_->port(), Token(alice_));
  ASSERT_TRUE(RunUntil([&] { return alice.guild().has_value(); }));
  nanommo::protocol::Input said;
  said.set_say("remember this");
  alice.Send(said);
  ASSERT_TRUE(RunUntil([&] { return !alice.heard().empty(); }));
  // Bob's never logged in, and his whisper waits.
  nanommo::protocol::Input whisper;
  whisper.mutable_whisper()->set_name(names_[bob_]);
  whisper.mutable_whisper()->set_text("psst");
  alice.Send(whisper);
  ASSERT_TRUE(RunUntil([&] {
    return std::ranges::any_of(alice.heard(), [&](const auto& line) {
      return line.to() == names_[bob_];
    });
  }));
  TestPlayer bob(io_, *client_tls_, server_->port(), Token(bob_));
  const auto heard = [&](const std::string& text, bool earlier) {
    return std::ranges::any_of(bob.heard(), [&](const auto& line) {
      return line.text() == text && line.earlier() == earlier &&
             line.name() == names_[alice_];
    });
  };
  EXPECT_TRUE(RunUntil([&] { return heard("remember this", true); }));
  EXPECT_TRUE(RunUntil([&] { return heard("psst", false); }));
  server_->SetChatLog(nullptr);
  EXPECT_TRUE(redis_
                  ->Command({"DEL", "chat:" + world_,
                             absl::StrCat("whispers:", world_, ":",
                                          absl::AsciiStrToLower(names_[bob_]))})
                  .ok());
}
