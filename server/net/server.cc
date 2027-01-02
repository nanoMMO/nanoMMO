#include "server/net/server.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/memory/memory.h"
#include "absl/strings/str_cat.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "asio/buffer.hpp"
#include "asio/socket_base.hpp"
#include "tracy/Tracy.hpp"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "server/login/consul.h"
#include "server/net/listen.h"
#include "server/net/shown.h"
#include "server/telemetry/tracing.h"
#include "server/world/tick.h"
#include "server/world/units.h"

namespace nanommo {

namespace {

constexpr std::chrono::seconds kClaimEvery{10};

std::string FactionName(const Content& content, uint32_t faction) {
  const auto found = content.factions.find(faction);
  return found != content.factions.end() ? found->second.name()
                                         : absl::StrCat(faction);
}

}  // namespace

absl::StatusOr<std::unique_ptr<Server>> Server::Create(
    asio::io_context& io, uint16_t port, asio::ssl::context& tls,
    Settings settings, const Content& content, const Services& services) {
  std::unique_ptr<Server> server = absl::WrapUnique(
      new Server(io, tls, std::move(settings), content, services));
  const absl::Status started = server->Start(port);
  if (!started.ok()) {
    return started;
  }
  return server;
}

Server::Server(asio::io_context& io, asio::ssl::context& tls, Settings settings,
               const Content& content, const Services& services)
    : acceptor_(io),
      tls_(tls),
      udp_(io),
      timer_(io),
      interval_(settings.interval),
      name_(std::move(settings.name)),
      metrics_(services.metrics),
      players_(services.players),
      events_(services.events),
      storage_(services.storage),
      copies_(settings.seed, content, services.battles != nullptr),
      clients_(metrics_),
      held_(name_, players_, services.tokens, copies_, clients_, metrics_),
      guilds_(name_, storage_, copies_, clients_, held_),
      friends_(name_, storage_, copies_, clients_, guilds_),
      chat_(name_, services.chat_log, storage_, copies_, clients_, guilds_,
            metrics_),
      parties_(name_, copies_, clients_, guilds_),
      campus_(name_, services.battles, copies_, clients_, held_),
      game_masters_(name_, services.caller, storage_, copies_, clients_, chat_),
      actions_(copies_, clients_, held_, parties_, services.storyteller,
               services.deliveries, metrics_),
      updates_(copies_, clients_),
      snapshots_(settings.seed, copies_, clients_,
                 {.inputs = inputs_,
                  .guilds = guilds_,
                  .campus = campus_,
                  .updates = updates_,
                  .game_masters = game_masters_,
                  .stories = services.storyteller != nullptr},
                 udp_, metrics_) {
  // Export the counters from 0, or rate() would miss the first increment.
  if (campus_.runs_here()) {
    std::vector<std::string> factions;
    for (const auto& [id, faction] : copies_.content().factions) {
      factions.push_back(faction.name());
    }
    metrics_.CountFactions(factions);
  }
}

int Server::players() const { return copies_.players(); }

void Server::SetCampus(std::optional<CampusListing> campus) {
  campus_.SetListing(std::move(campus));
}

void Server::SetHome(std::optional<protocol::WorldListing> home) {
  campus_.SetHome(std::move(home));
}

void Server::SetGameMasters(std::set<std::string> names) {
  game_masters_.SetNames(std::move(names));
}

void Server::SetLiveParty(std::string leader) {
  parties_.SetLiveParty(std::move(leader));
}

uint16_t Server::port() const {
  std::error_code ignored;
  return acceptor_.local_endpoint(ignored).port();
}

absl::Status Server::Start(uint16_t port) {
  // With port 0 the system picks the TCP port, which may be taken on UDP.
  const std::vector<uint16_t> ports = PortsToTry(port);
  const absl::Status listening = ListenAndBind(acceptor_, udp_, ports);
  if (!listening.ok()) {
    return listening;
  }
  instance_ = InstanceId({.name = name_, .port = this->port()});
  // All datagrams share this socket, and Linux's default is about 200 KB.
  std::error_code ignored;
  udp_.set_option(asio::socket_base::send_buffer_size(4 * 1024 * 1024),
                  ignored);
  Accept();
  Receive();
  timer_.expires_after(interval_);
  timer_.async_wait([this](std::error_code) { Tick(); });
  return absl::OkStatus();
}

void Server::Accept() {
  acceptor_.async_accept([this](std::error_code error,
                                asio::ip::tcp::socket socket) {
    if (!error) {
      auto id = std::make_shared<uint32_t>(0);

      const auto on_message = [this, id](Session& session,
                                         const std::string& bytes) {
        ZoneScopedN("message");
        metrics_.AddMessageReceived();
        if (*id == 0) {
          HandleHello({.session = session.shared_from_this(), .id = id}, bytes);
          return;
        }
        // Ignore input from players already moved to another instance.
        protocol::Input input;
        if (held_.Holds(*id) && copies_.Of(*id) != nullptr &&
            input.ParseFromString(bytes)) {
          HandleInput(*id, input);
        }
      };
      const auto on_close = [this, id] {
        if (*id != 0) {
          Leave(*id);
        }
      };
      const auto on_full = [this, id] {
        LOG(WARNING) << "player " << *id
                     << " stopped reading, so the server let them go";
        metrics_.AddStalled();
      };
      std::make_shared<Session>(std::move(socket), tls_, on_message, on_close,
                                on_full)
          ->Start();
    }
    Accept();
  });
}

void Server::HandleInput(uint32_t id, const protocol::Input& input) {
  World& land = *copies_.WorldOf(id);
  snapshots_.Heard(id, input);
  inputs_.Take(land, id, input);
  if (input.respawn()) {
    land.Respawn(id);
  }
  if (input.has_walk_to()) {
    inputs_.WalkTo(land, id, FromProtocol(input.walk_to()));
  }
  if (input.skill() != 0) {
    land.UseSkill(id, input.skill());
  }
  chat_.Act(id, input);
  actions_.ActWithNpcs(id, input);
  game_masters_.Act(id, input);
  campus_.Act(id, input);
  if (input.has_item()) {
    actions_.Item(id, input.item());
  }
  if (input.has_guild() && !handing_over_) {
    if (input.guild().has_say()) {
      chat_.GuildSay(id, input);
    } else {
      guilds_.Act(id, input.guild());
    }
  }
  if (input.has_friends() && !handing_over_) {
    friends_.Act(id, input.friends());
  }
  if (input.has_party()) {
    parties_.Act(id, input.party());
  }
  actions_.Act(id, input);
  game_masters_.Moderate(id, input);
}

void Server::HandleHello(Greeting greeting, const std::string& bytes) {
  greeting.arrived = absl::Now();
  if (!greeting.hello.ParseFromString(bytes)) {
    LOG(WARNING) << "refused a client: not a hello";
    greeting.session->Close();
    return;
  }
  greeting.session->Pause();
  struct Redeemed {
    absl::StatusOr<uint32_t> id;
    SpanContext issuer;
  };
  // Copied first, since the arguments of a call have no order.
  const std::string token = greeting.hello.token();
  storage_.Run(
      [token](Stores& stores) {
        SpanContext issuer;
        absl::StatusOr<uint32_t> id = stores.tokens.Redeem(token, &issuer);
        return Redeemed{.id = std::move(id), .issuer = issuer};
      },
      [this, greeting = std::move(greeting)](const Redeemed& redeemed) mutable {
        greeting.issuer = redeemed.issuer;
        Admit(std::move(greeting), redeemed.id);
      });
}

void Server::Admit(Greeting greeting, const absl::StatusOr<uint32_t>& id) {
  // A second lease would take the first's place, so the check comes before it.
  if (!id.ok() || copies_.Of(*id) != nullptr || joining_.contains(*id)) {
    Span span = StartSpan("hello", SpanKind::kServer, greeting.issuer,
                          greeting.arrived);
    // Redis being unreachable is a server error, unlike a bad token.
    if (!id.ok() && !absl::IsNotFound(id.status()) &&
        !absl::IsInvalidArgument(id.status())) {
      LOG(ERROR) << "couldn't redeem a token: " << id.status();
      span.SetError(id.status().ToString());
    } else {
      LOG(WARNING) << "refused a client: unknown token, or already playing";
      span.SetAttribute("nanommo.refused", "unknown token, or already playing");
    }
    greeting.session->Close();
    return;
  }
  joining_.insert(*id);
  const SpanContext issuer = greeting.issuer;
  const absl::Time arrived = greeting.arrived;
  storage_.Run(
      [world = name_, instance = instance_, id = *id, issuer,
       arrived](Stores& stores) {
        return Load(stores, world, instance, id, issuer, arrived);
      },
      [this, id = *id,
       greeting = std::move(greeting)](absl::StatusOr<Loaded> loaded) {
        joining_.erase(id);
        if (!loaded.ok()) {
          greeting.session->Close();
          return;
        }
        Join(greeting, id, *std::move(loaded));
      });
}

absl::StatusOr<Server::Loaded> Server::Load(
    Stores& stores, const std::string& world, const std::string& instance,
    uint32_t id, const SpanContext& issuer, absl::Time arrived) {
  Span span = StartSpan("hello", SpanKind::kServer, issuer, arrived);
  span.SetAttribute("nanommo.player", id);
  absl::StatusOr<std::string> lease = stores.cache.Lease(world, id, instance);
  if (!lease.ok()) {
    if (absl::IsFailedPrecondition(lease.status())) {
      LOG(WARNING) << "refused player " << id << ": "
                   << lease.status().message();
      span.SetAttribute("nanommo.refused", lease.status().message());
    } else {
      LOG(ERROR) << "couldn't lease player " << id << ": " << lease.status();
      span.SetError(lease.status().ToString());
    }
    return lease.status();
  }
  absl::StatusOr<Player> player = stores.players.Load(world, id);
  if (!player.ok()) {
    LOG(ERROR) << "couldn't load player " << id << ": " << player.status();
    span.SetError(player.status().ToString());
    stores.cache.Release(world, id, *lease).IgnoreError();
    return player.status();
  }
  return Loaded{.lease = *std::move(lease),
                .player = *std::move(player),
                .guild = stores.guilds.Of(id),
                .friends = FriendService::Read(stores, world, id)};
}

void Server::Join(const Greeting& greeting, uint32_t id, Loaded loaded) {
  Player& player = loaded.player;
  std::optional<Return> back;
  std::string_view refused;
  // A world that has handed the players over ticks no more.
  if (handing_over_ || greeting.session->closed()) {
    refused = "disconnected, or the world is handing over";
  } else if (campus_.runs_here()) {
    back = campus_.PlaceAtBase(player);
    refused = back ? "" : "sworn to no faction";
  }
  if (!refused.empty()) {
    LOG(WARNING) << "refused player " << id << ": " << refused;
    players_.Release(name_, id, loaded.lease).IgnoreError();
    greeting.session->Close();
    return;
  }
  const bool game_master = game_masters_.Contains(player.name);
  player.invincible = !campus_.runs_here() && game_master;
  MoveTo(player, InWorld(player.land, At(player)));
  *greeting.id = id;
  copies_.Join(id, player);
  clients_.Add(id, greeting.session);
  held_.Add(id, player, loaded.lease, back);
  guilds_.Add(id, loaded.guild);
  friends_.Add(id, std::move(loaded.friends));
  parties_.JoinLiveParty(id, player.name, game_master);
  updates_.Add(id, greeting.hello.drops(), greeting.hello.harvests());
  snapshots_.Add(id, greeting.hello.changes());
  udp_tokens_[greeting.hello.token()] = id;
  actions_.Claim({id});
  guilds_.Announce(id, true);
  friends_.Announce(id, true);
  chat_.SendEarlier(id);
  campus_.Greet(id);
  LOG(INFO) << player.name << " joined, as player " << id << ", with lease "
            << loaded.lease;
  greeting.session->Resume();
}

void Server::Leave(uint32_t id) {
  if (held_.DeferLeave(id, [this, id] { Leave(id); })) {
    return;
  }
  LOG(INFO) << copies_.PlayerOf(id).name << " left";
  if (!handing_over_) {
    guilds_.Announce(id, false);
    friends_.Announce(id, false);
  }
  if (held_.Holds(id)) {
    const absl::StatusOr<std::set<uint32_t>> lost = held_.Save({id});
    if (!lost.ok() || !lost->empty()) {
      copies_.BagLost(id);
    }
  }
  held_.Release(id);
  parties_.Leave(id);
  copies_.Leave(id);
  clients_.Remove(id);
  inputs_.Leave(id);
  guilds_.Leave(id);
  friends_.Leave(id);
  updates_.Remove(id);
  snapshots_.Remove(id);
  std::erase_if(udp_tokens_,
                [id](const auto& token) { return token.second == id; });
}

void Server::Receive() {
  udp_.async_receive_from(
      asio::buffer(datagram_), sender_,
      [this](std::error_code error, std::size_t size) {
        protocol::Hello hello;
        if (!error &&
            hello.ParseFromArray(datagram_.data(), static_cast<int>(size))) {
          const auto token = udp_tokens_.find(hello.token());
          if (token != udp_tokens_.end()) {
            snapshots_.SetAddress(token->second, sender_);
          }
        }
        Receive();
      });
}

int Server::HandOver(const std::string& host, uint16_t port) {
  // The Hello spans on the next instance join this trace.
  Span span = StartSpan("hand over", SpanKind::kInternal);
  span.SetAttribute("nanommo.next", absl::StrCat(host, ":", port));
  // Stops ticks and item changes. The next instance loads what is saved below.
  handing_over_ = true;
  actions_.Stop();
  std::error_code ignored;
  acceptor_.close(ignored);
  held_.SaveAll();
  const std::vector<uint32_t> everyone = clients_.Ids();
  const Sentence off =
      Msg("The duel's off, as the world moves to the next instance.");
  for (const uint32_t id : everyone) {
    if (const uint32_t other = copies_.WorldOf(id)->dueling().CallOff(id);
        other != 0) {
      clients_.Notify(id, off);
      clients_.Notify(other, off);
    }
  }
  updates_.SendDuels();
  const int told = held_.Move(everyone, host, port);
  span.SetAttribute("nanommo.players", told);
  return told;
}

void Server::Tick() {
  ZoneScoped;
  if (handing_over_) {
    return;
  }
  const auto start = std::chrono::steady_clock::now();
  ApplyInputs();
  guilds_.ReadWars();
  campus_.Step();
  ClaimDeliveries();
  guilds_.SettleGold(held_.Ids());
  copies_.Step(interval_);
  metrics_.ObserveMonsters(copies_.thinking().monsters,
                           copies_.thinking().took);
  if (campus_.runs_here()) {
    metrics_.ObserveField(copies_.thinking().field);
  }
  for (const Notice& notice : copies_.TakeNotices()) {
    clients_.Notify(notice.player, notice.message, notice.channel,
                    notice.refused);
  }
  std::vector<WarKill> kills = copies_.TakeWarKills();
  guilds_.TellKills(kills);
  CountBattle();
  const std::vector<WarKill> scored = Scored(std::move(kills));
  const std::vector<Event> happened = copies_.TakeEvents();
  RecordEvents(happened);
  CountUnits();
  held_.SaveTick(scored);
  held_.RenewLeases();
  SendNews(happened);
  metrics_.ObserveTick(std::chrono::steady_clock::now() - start);
  TracyPlot("players", static_cast<int64_t>(players()));
  FrameMark;
  // From the last expiry, to avoid drift.
  const auto now = std::chrono::steady_clock::now();
  const auto next = NextTick(timer_.expiry(), now, interval_);
  if (next != timer_.expiry() + interval_) {
    LOG(WARNING) << absl::FormatDuration(
                        absl::FromChrono(now - timer_.expiry() - interval_))
                 << " behind, so the ticks missed are let go";
  }
  timer_.expires_at(next);
  timer_.async_wait([this](std::error_code) { Tick(); });
}

void Server::ApplyInputs() {
  ZoneScoped;
  inputs_.Apply([this](uint32_t id) { return copies_.WorldOf(id); });
}

void Server::ClaimDeliveries() {
  const auto now = std::chrono::steady_clock::now();
  if (now - claimed_ < kClaimEvery) {
    return;
  }
  claimed_ = now;
  const std::vector<uint32_t> here = held_.Ids();
  actions_.Claim({here.begin(), here.end()});
}

void Server::CountBattle() {
  for (const BattleKill& kill : copies_.TakeBattleKills()) {
    campus_.CountKill(kill.faction);
    metrics_.AddBattleKill(FactionName(copies_.content(), kill.faction));
    LOG(INFO) << copies_.PlayerOf(kill.killer).name << " killed "
              << copies_.PlayerOf(kill.victim).name << ", for faction "
              << kill.faction;
  }
  for (const Capture& capture : copies_.TakeCaptures()) {
    metrics_.AddCapture(FactionName(copies_.content(), capture.to));
    LOG(INFO) << "faction " << capture.to << " took standard " << capture.point
              << " from faction " << capture.from;
  }
  for (const Razing& razing : copies_.TakeRazings()) {
    metrics_.AddTowerTaken(FactionName(copies_.content(), razing.to));
    LOG(INFO) << "faction " << razing.to << " took a tower of faction "
              << razing.from << (razing.last ? ", the last one" : "");
  }
}

std::vector<WarKill> Server::Scored(std::vector<WarKill> kills) {
  // A victim scores at most once per five minutes.
  const auto now = std::chrono::steady_clock::now();
  std::erase_if(kills, [this, now](const WarKill& kill) {
    return !scoring_.Scores(kill, now);
  });
  // Deduplication id, since the saver may process a kill twice.
  for (WarKill& kill : kills) {
    kill.id = RandomHex();
  }
  // Compared with the scores in MySQL by tools/bench/chaos.sh.
  metrics_.AddWarKills(kills.size());
  return kills;
}

void Server::RecordEvents(const std::vector<Event>& happened) {
  ZoneScoped;
  if (happened.empty()) {
    return;
  }
  const absl::Time now = absl::Now();
  std::vector<std::string> rows;
  rows.reserve(happened.size());
  for (const Event& event : happened) {
    if (ForAnalytics(event.kind)) {
      rows.push_back(Row(event, copies_.content(), name_, now));
    }
  }
  if (rows.empty()) {
    return;
  }
  const absl::Status added = events_.Add(rows);
  if (!added.ok()) {
    LOG(ERROR) << "couldn't record " << rows.size() << " events: " << added;
  }
}

void Server::CountUnits() {
  std::vector<std::size_t> in_land(Lands().size());
  std::vector<std::size_t> copies_of(Lands().size());
  std::vector<std::size_t> living(Lands().size());
  for (const auto& [id, copy] : copies_.all()) {
    for (const auto& [player_id, player] : copy.world.players()) {
      ++in_land[player.land];
    }
    for (const auto& [monster_id, monster] : copy.world.monsters()) {
      living[copy.LandAt(At(monster))] +=
          monster.motion != Motion::kDead ? 1 : 0;
    }
    for (int land = 0; land < std::ssize(Lands()); ++land) {
      copies_of[land] += copy.Has(land) ? 1 : 0;
    }
  }
  for (std::size_t land = 0; land < Lands().size(); ++land) {
    metrics_.SetPlayers(Lands()[land].name, in_land[land]);
    metrics_.SetCopies(Lands()[land].name, copies_of[land]);
    metrics_.SetMonsters(Lands()[land].name, living[land]);
  }
}

void Server::SendNews(const std::vector<Event>& happened) {
  snapshots_.Send();
  // After the snapshots, so TCP clients know the units an event refers to.
  updates_.SendEvents(happened);
  updates_.SendDrops();
  updates_.SendHarvests();
  chat_.SendLines();
  updates_.SendBags();
  updates_.SendQuests();
  guilds_.SendNews();
  friends_.SendNews();
  updates_.SendTrades();
  updates_.SendDuels();
  parties_.SendNews();
}

}  // namespace nanommo
