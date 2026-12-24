#include "server/net/server.h"

#include <algorithm>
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

#include "common/protocol/framing.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "server/login/consul.h"
#include "server/net/listen.h"
#include "server/telemetry/tracing.h"
#include "server/world/tick.h"
#include "server/world/weather.h"

namespace nanommo {

namespace {

constexpr int kChatBurst = 5;
constexpr std::chrono::seconds kChatRefill{2};

// A story takes up to 100 tokens of inference.
constexpr int kStoryBurst = 1;
constexpr std::chrono::seconds kStoryRefill{10};

constexpr int kItemBurst = 10;
constexpr std::chrono::milliseconds kItemRefill{100};

// The tick blocks on a MySQL transaction per guild action.
constexpr int kGuildBurst = 3;
constexpr std::chrono::seconds kGuildRefill{1};

constexpr int kDuelBurst = 3;
constexpr std::chrono::seconds kDuelRefill{1};

constexpr int kCraftBurst = 3;
constexpr std::chrono::seconds kCraftRefill{1};

// The tick blocks on a MySQL INSERT per report.
constexpr int kReportBurst = 3;
constexpr std::chrono::minutes kReportRefill{1};

constexpr std::chrono::seconds kClaimEvery{10};

std::string FactionName(const Content& content, uint32_t faction) {
  const auto found = content.factions.find(faction);
  return found != content.factions.end() ? found->second.name()
                                         : absl::StrCat(faction);
}

}  // namespace

absl::StatusOr<std::unique_ptr<Server>> Server::Create(
    asio::io_context& io, uint16_t port, asio::ssl::context& tls,
    std::chrono::nanoseconds interval, std::string name, uint32_t seed,
    const Content& content, Metrics& metrics, Tokens& tokens, Players& players,
    Guilds& guilds, Events& events, Storyteller& storyteller,
    Battles* battles) {
  std::unique_ptr<Server> server = absl::WrapUnique(
      new Server(io, tls, interval, std::move(name), seed, content, metrics,
                 tokens, players, guilds, events, storyteller, battles));
  const absl::Status started = server->Start(port);
  if (!started.ok()) {
    return started;
  }
  return server;
}

Server::Server(asio::io_context& io, asio::ssl::context& tls,
               std::chrono::nanoseconds interval, std::string name,
               uint32_t seed, const Content& content, Metrics& metrics,
               Tokens& tokens, Players& players, Guilds& guilds, Events& events,
               Storyteller& storyteller, Battles* battles)
    : acceptor_(io),
      tls_(tls),
      udp_(io),
      timer_(io),
      interval_(interval),
      name_(std::move(name)),
      seed_(seed),
      copies_(seed, content, battles != nullptr),
      metrics_(metrics),
      tokens_(tokens),
      players_(players),
      guilds_(guilds),
      events_(events),
      storyteller_(storyteller),
      battles_(battles) {
  // Export the counters from 0, or rate() would miss the first increment.
  if (battles_ != nullptr) {
    std::vector<std::string> factions;
    for (const auto& [id, faction] : copies_.content().factions) {
      factions.push_back(faction.name());
    }
    metrics_.CountFactions(factions);
  }
}

int Server::players() const { return copies_.players(); }

int64_t Server::closes() const {
  if (battles_ != nullptr) {
    return closes_.value_or(0);
  }
  return campus_ ? campus_->closes : 0;
}

int64_t Server::fights() const {
  if (battles_ != nullptr) {
    return closes_ ? fights_ : 0;
  }
  return campus_ ? campus_->fights : 0;
}

void Server::SetGameMasters(std::set<std::string> names) {
  game_masters_ = std::move(names);
}

void Server::SetLiveParty(std::string leader) {
  live_party_ = std::move(leader);
}

void Server::SetCaller(Battles* caller) { caller_ = caller; }

void Server::SetDeliveries(Deliveries* deliveries) { deliveries_ = deliveries; }

void Server::SetChatLog(ChatLog* log) { chat_log_ = log; }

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

World* Server::WorldOf(uint32_t id) {
  Copy* copy = copies_.Of(id);
  return copy != nullptr ? &copy->world : nullptr;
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
          *id = HandleHello(session, bytes);
          return;
        }
        // Ignore input from players already moved to another instance.
        if (!leases_.contains(*id)) {
          return;
        }
        protocol::Input input;
        World* land = WorldOf(*id);
        if (land != nullptr && input.ParseFromString(bytes)) {
          Remembered& remembered = remembered_[*id];
          remembered.Heard(input.seen());
          for (const uint32_t before : input.seen_before()) {
            remembered.Heard(input.seen() - before);
          }
          inputs_.Take(*land, *id, input);
          if (input.respawn()) {
            land->Respawn(*id);
          }
          if (input.has_walk_to()) {
            land->WalkTo(*id, FromProtocol(input.walk_to()));
          }
          if (input.skill() != 0) {
            land->UseSkill(*id, input.skill());
          }
          if (!input.say().empty()) {
            Say(*id, input.say(), input.link(), input.mark());
          }
          if (input.has_whisper()) {
            Whisper(*id, input.whisper(), input.link(), input.mark());
          }
          if (!input.nearby().empty()) {
            SayNearby(*id, input.nearby(), input.link(), input.mark());
          }
          if (input.emote() != 0) {
            Emote(*id, input.emote());
          }
          if (input.roll() != 0) {
            Roll(*id, input.roll());
          }
          if (input.has_talk()) {
            Talk(*id, input.talk());
          }
          if (input.has_learn()) {
            Learn(*id, input.learn());
          }
          if (input.has_buy()) {
            Buy(*id, input.buy());
          }
          if (input.has_design()) {
            if (const absl::Status designed = land->Design(*id, input.design());
                !designed.ok()) {
              Refuse(*id, SentenceOf(designed));
            }
          }
          if (input.has_take()) {
            TakeQuest(*id, input.take());
          }
          if (input.has_hear()) {
            Hear(*id, input.hear());
          }
          if (input.has_turn_in()) {
            TurnIn(*id, input.turn_in());
          }
          if (input.give_up() != 0) {
            GiveUp(*id, input.give_up());
          }
          if (input.has_teleport()) {
            Teleport(*id, input.teleport());
          }
          if (input.has_summon()) {
            Summon(*id, input.summon());
          }
          if (input.has_side()) {
            SideWith(*id, input.side());
          }
          if (input.vanish()) {
            Vanish(*id);
          }
          if (input.invincible()) {
            Shield(*id);
          }
          if (input.has_battle()) {
            CallBattle(*id, input.battle(),
                       input.has_lobby()
                           ? std::optional<uint32_t>(input.lobby())
                           : std::nullopt);
          }
          if (input.has_time()) {
            SetTime(*id, input.time());
          }
          if (input.has_weather()) {
            SetWeather(*id, input.weather());
          }
          if (input.has_give()) {
            GiveItem(*id, input.give());
          }
          if (input.gold() != 0) {
            GiveGold(*id, input.gold());
          }
          if (!input.teach().empty()) {
            Teach(*id, input.teach());
          }
          if (input.enlist() != 0) {
            Enlist(*id, input.enlist());
          }
          if (input.march() != 0) {
            March(*id, input.march());
          }
          if (input.has_item()) {
            Item(*id, input.item());
          }
          if (input.has_guild()) {
            Guild(*id, input.guild(), input.link(), input.mark());
          }
          if (input.has_party()) {
            ActInParty(*id, input.party());
          }
          if (input.has_trade()) {
            Trade(*id, input.trade());
          }
          if (input.has_duel()) {
            Duel(*id, input.duel());
          }
          if (input.has_craft()) {
            Craft(*id, input.craft());
          }
          if (input.has_fish()) {
            Fish(*id, input.fish());
          }
          if (input.ride()) {
            const absl::Status done = WorldOf(*id)->Ride(*id);
            if (!done.ok()) {
              Refuse(*id, SentenceOf(done));
            }
          }
          if (input.has_through()) {
            const auto party = parties_.all().find(parties_.Of(*id));
            const absl::Status gone = copies_.GoThrough(
                *id, input.through(),
                party != parties_.all().end()
                    ? std::span<const uint32_t>(party->second.members)
                    : std::span<const uint32_t>());
            if (!gone.ok()) {
              Refuse(*id, SentenceOf(gone));
            }
          }
          if (input.has_mute()) {
            Mute(*id, input.mute());
          }
          if (input.has_report()) {
            Report(*id, input.report());
          }
          // Last, since a game master can kick or ban their own character.
          if (!input.kick().empty()) {
            KickOut(*id, input.kick());
          }
          if (!input.ban().empty()) {
            Ban(*id, input.ban(), true);
          }
          if (!input.unban().empty()) {
            Ban(*id, input.unban(), false);
          }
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

uint32_t Server::HandleHello(Session& session, const std::string& bytes) {
  // The parent span is stored with the token, so it's known after Redeem.
  const absl::Time arrived = absl::Now();
  protocol::Hello hello;
  SpanContext issuer;
  const absl::StatusOr<uint32_t> id =
      hello.ParseFromString(bytes) ? tokens_.Redeem(hello.token(), &issuer)
                                   : absl::InvalidArgumentError("not a hello");
  Span span = StartSpan("hello", SpanKind::kServer, issuer, arrived);
  if (!id.ok() || WorldOf(*id) != nullptr) {
    // Redis being unreachable is a server error, unlike a bad token.
    if (!id.ok() && !absl::IsNotFound(id.status()) &&
        !absl::IsInvalidArgument(id.status())) {
      LOG(ERROR) << "couldn't redeem a token: " << id.status();
      span.SetError(id.status().ToString());
    } else {
      LOG(WARNING) << "refused a client: unknown token, or already playing";
      span.SetAttribute("nanommo.refused", "unknown token, or already playing");
    }
    session.Close();
    return 0;
  }
  span.SetAttribute("nanommo.player", *id);
  const absl::StatusOr<std::string> lease =
      players_.Lease(name_, *id, instance_);
  if (!lease.ok()) {
    if (absl::IsFailedPrecondition(lease.status())) {
      LOG(WARNING) << "refused player " << *id << ": "
                   << lease.status().message();
      span.SetAttribute("nanommo.refused", lease.status().message());
    } else {
      LOG(ERROR) << "couldn't lease player " << *id << ": " << lease.status();
      span.SetError(lease.status().ToString());
    }
    session.Close();
    return 0;
  }
  absl::StatusOr<Player> player = players_.Load(name_, *id);
  if (!player.ok()) {
    LOG(ERROR) << "couldn't load player " << *id << ": " << player.status();
    span.SetError(player.status().ToString());
    players_.Release(name_, *id, *lease).IgnoreError();
    session.Close();
    return 0;
  }
  if (battles_ != nullptr) {
    const std::optional<Place> base =
        BaseOf(copies_.content().campus, player->faction);
    if (!base) {
      LOG(WARNING) << "refused player " << *id << ": sworn to no faction";
      span.SetAttribute("nanommo.refused", "sworn to no faction");
      players_.Release(name_, *id, *lease).IgnoreError();
      session.Close();
      return 0;
    }
    returns_[*id] = {.land = player->land, .x = player->x, .z = player->z};
    player->land = BattleLand();
    MoveTo(*player, PositionOf(*base));
  }
  player->invincible =
      battles_ == nullptr && game_masters_.contains(player->name);
  copies_.Join(*id, *player);
  // Always from MySQL, since other instances change guilds too.
  const absl::StatusOr<Membership> membership = guilds_.Of(*id);
  if (membership.ok()) {
    members_[*id] = *membership;
    WorldOf(*id)->SetGuild(*id, membership->guild);
    RefreshGuild(membership->guild);
  } else if (!absl::IsNotFound(membership.status())) {
    LOG(ERROR) << "couldn't load player " << *id
               << "'s guild: " << membership.status();
  }
  guild_news_.insert(*id);
  JoinLiveParty(*id, player->name);
  // Force a full snapshot, which carries the NPCs and designs.
  broadcasts_ = 0;
  saved_[*id] = ProgressOf(*player, ReturnOf(*id));
  leases_[*id] = *lease;
  sessions_[*id] = session.shared_from_this();
  if (hello.changes()) {
    take_changes_.insert(*id);
  }
  if (hello.drops()) {
    take_drops_.insert(*id);
  }
  limits_.emplace(*id,
                  Limits{.chat = TokenBucket(kChatBurst, kChatRefill),
                         .story = TokenBucket(kStoryBurst, kStoryRefill),
                         .item = TokenBucket(kItemBurst, kItemRefill),
                         .guild = TokenBucket(kGuildBurst, kGuildRefill),
                         .duel = TokenBucket(kDuelBurst, kDuelRefill),
                         .craft = TokenBucket(kCraftBurst, kCraftRefill),
                         .report = TokenBucket(kReportBurst, kReportRefill)});
  udp_tokens_[hello.token()] = *id;
  Claim({*id});
  GuildOnline(*id, true);
  SendEarlier(*id);
  if (const Copy* copy = copies_.Of(*id); copy != nullptr && copy->lobby != 0) {
    const int64_t left = std::max<int64_t>(fights_ - UnixMs() / 1000, 0);
    Notify(*id, MsgN("Your faction gathers in its lobby, and the fight starts "
                     "in $0 minute.",
                     "Your faction gathers in its lobby, and the fight starts "
                     "in $0 minutes.",
                     (left + 59) / 60, (left + 59) / 60));
  }
  LOG(INFO) << player->name << " joined, as player " << *id << ", with lease "
            << *lease;
  return *id;
}

void Server::Leave(uint32_t id) {
  LOG(INFO) << WorldOf(id)->players().at(id).name << " left";
  if (!handing_over_) {
    GuildOnline(id, false);
  }
  if (!handing_over_) {
    const absl::StatusOr<std::set<uint32_t>> lost = Save({id});
    if (!lost.ok() || !lost->empty()) {
      copies_.BagLost(id);
    }
  }
  // Release it, or the next login would have to wait for the TTL.
  if (const auto lease = leases_.find(id); lease != leases_.end()) {
    const absl::Status released = players_.Release(name_, id, lease->second);
    if (!released.ok()) {
      LOG(ERROR) << "couldn't release player " << id
                 << "'s lease: " << released;
    }
    leases_.erase(lease);
  }
  LeaveParty(id);
  for (const uint32_t asked : parties_.Forget(id)) {
    party_news_.insert(asked);
  }
  party_news_.erase(id);
  copies_.Leave(id);
  saved_.erase(id);
  returns_.erase(id);
  sessions_.erase(id);
  limits_.erase(id);
  inputs_.Leave(id);
  remembered_.erase(id);
  take_changes_.erase(id);
  take_drops_.erase(id);
  told_drops_.erase(id);
  if (const auto member = members_.find(id); member != members_.end()) {
    const uint32_t guild = member->second.guild;
    members_.erase(member);
    RefreshGuild(guild);
  }
  guild_news_.erase(id);
  sent_bags_.erase(id);
  sent_quests_.erase(id);
  std::erase_if(udp_tokens_,
                [id](const auto& token) { return token.second == id; });
  udp_clients_.erase(id);
}

void Server::Refuse(uint32_t id, const absl::Status& why) {
  if (absl::IsUnavailable(why) || absl::IsInternal(why) ||
      absl::IsAborted(why)) {
    LOG(ERROR) << "an action of player " << id << " failed: " << why;
    Refuse(id, Msg("That didn't work. Try again."));
    return;
  }
  Refuse(id, SentenceOf(why));
}

void Server::Refuse(uint32_t id, const Sentence& why,
                    protocol::Channel channel) {
  Notify(id, why.message, channel, true);
}

void Server::Notify(uint32_t id, const Sentence& said,
                    protocol::Channel channel) {
  Notify(id, said.message, channel);
}

void Server::Notify(uint32_t id, const protocol::Message& message,
                    protocol::Channel channel, bool refused) {
  protocol::World notice;
  protocol::Chat* line = notice.add_chat();
  *line->mutable_message() = message;
  line->set_channel(channel);
  line->set_refused(refused);
  sessions_.at(id)->Send(Frame(notice));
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
            udp_clients_[token->second] = sender_;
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
  std::error_code ignored;
  acceptor_.close(ignored);
  SaveChanged();
  const Sentence off =
      Msg("The duel's off, as the world moves to its next instance.");
  for (const auto& [id, session] : sessions_) {
    if (const uint32_t other = WorldOf(id)->CallOffDuel(id); other != 0) {
      Notify(id, off);
      Notify(other, off);
    }
  }
  SendDuels();
  std::vector<uint32_t> everyone;
  everyone.reserve(sessions_.size());
  for (const auto& [id, session] : sessions_) {
    everyone.push_back(id);
  }
  const int told = Move(everyone, host, port);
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
  ReadWars();
  ReadWindow();
  StartFight();
  if (start - claimed_ >= kClaimEvery) {
    claimed_ = start;
    std::set<uint32_t> here;
    for (const auto& [id, lease] : leases_) {
      here.insert(id);
    }
    Claim(std::move(here));
  }
  copies_.Step(interval_);
  metrics_.ObserveMonsters(copies_.thinking().monsters,
                           copies_.thinking().took);
  if (battles_ != nullptr) {
    metrics_.ObserveField(copies_.thinking().field);
  }
  for (const Notice& notice : copies_.TakeNotices()) {
    if (sessions_.contains(notice.player)) {
      Notify(notice.player, notice.message, notice.channel, notice.refused);
    }
  }
  std::vector<WarKill> kills = copies_.TakeWarKills();
  TellKills(kills);
  for (const BattleKill& kill : copies_.TakeBattleKills()) {
    ++kills_[kill.faction];
    metrics_.AddBattleKill(FactionName(copies_.content(), kill.faction));
    LOG(INFO) << WorldOf(kill.killer)->players().at(kill.killer).name
              << " killed "
              << WorldOf(kill.victim)->players().at(kill.victim).name
              << ", for faction " << kill.faction;
  }
  for (const Capture& capture : copies_.TakeCaptures()) {
    metrics_.AddCapture(FactionName(copies_.content(), capture.to));
    LOG(INFO) << "faction " << capture.to << " took standard " << capture.point
              << " from faction " << capture.from;
  }
  for (const Razing& razing : copies_.TakeRazings()) {
    metrics_.AddTowerTaken(FactionName(copies_.content(), razing.to));
    LOG(INFO) << "faction " << razing.to << " took a tower of faction "
              << razing.from << (razing.last ? ", its last" : "");
  }
  // A victim scores at most once per five minutes.
  std::erase_if(kills, [this, start](const WarKill& kill) {
    return !scoring_.Scores(kill, start);
  });
  // Deduplication id, since the saver may process a kill twice.
  for (WarKill& kill : kills) {
    kill.id = RandomHex();
  }
  // Compared with the scores in MySQL by tools/bench/chaos.sh.
  metrics_.AddWarKills(kills.size());
  const std::vector<Event> happened = copies_.TakeEvents();
  RecordEvents(happened);
  std::vector<std::size_t> in_land(Lands().size());
  std::vector<std::size_t> copies_of(Lands().size());
  std::vector<std::size_t> living(Lands().size());
  for (const auto& [id, copy] : copies_.all()) {
    in_land[copy.land] += copy.world.players().size();
    living[copy.land] += static_cast<std::size_t>(std::ranges::count_if(
        copy.world.monsters(),
        [](const auto& each) { return each.second.motion != Motion::kDead; }));
    ++copies_of[copy.land];
  }
  for (std::size_t land = 0; land < Lands().size(); ++land) {
    metrics_.SetPlayers(Lands()[land].name, in_land[land]);
    metrics_.SetCopies(Lands()[land].name, copies_of[land]);
    metrics_.SetMonsters(Lands()[land].name, living[land]);
  }
  SaveChanged(kills);
  RenewLeases();
  Broadcast();
  ShowEvents(happened);
  SendDrops();
  SendChat();
  SendBags();
  SendQuests();
  SendGuilds();
  SendTrades();
  SendDuels();
  SendParties();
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
  inputs_.Apply([this](uint32_t id) { return WorldOf(id); });
}

}  // namespace nanommo
