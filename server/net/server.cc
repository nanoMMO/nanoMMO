#include "server/net/server.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "absl/memory/memory.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "asio/buffer.hpp"
#include "asio/socket_base.hpp"
#include "tracy/Tracy.hpp"

#include "common/content/campus.h"
#include "common/protocol/chat.h"
#include "common/protocol/clock.h"
#include "common/protocol/framing.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "server/login/consul.h"
#include "server/net/interest.h"
#include "server/net/listen.h"
#include "server/net/shown.h"
#include "server/telemetry/tracing.h"
#include "server/world/field.h"
#include "server/world/inputs.h"
#include "server/world/levels.h"
#include "server/world/stories.h"
#include "server/world/tick.h"
#include "server/world/weather.h"

namespace nanommo {

namespace {

// Ticks between full snapshots. 1 s.
constexpr int kFullEvery = 20;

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

// The lease TTL is 10 s, which leaves room for failed renewals.
constexpr std::chrono::seconds kRenewEvery{1};

// Same as the saver's flush interval.
constexpr std::chrono::seconds kReadWarsEvery{5};

constexpr std::chrono::seconds kReadWindowEvery{1};

constexpr std::chrono::seconds kClaimEvery{10};

// Ticks. 5 Hz.
constexpr int kPartyEvery = 4;

// Seconds. A later arrival would find Campus Martius closing.
constexpr int64_t kLastMinute = 60;

Progress ProgressOf(const Player& player, const Return* back) {
  Progress progress{.x = player.x,
                    .z = player.z,
                    .experience = player.experience,
                    .health = player.health,
                    .land = player.land,
                    .weapon = MainHandOf(player),
                    .skills = player.skills,
                    .designs = player.designs,
                    .items_revision = player.inventory.revision(),
                    .quests = player.quests,
                    .quests_done = player.quests_done,
                    .flags = player.flags,
                    .professions = player.professions,
                    .quests_revision = player.quests_revision,
                    .faction = player.faction};
  // Save dead players as respawned, at the center of the land with full health.
  if (player.motion == Motion::kDead) {
    progress.x = 0.0f;
    progress.z = 0.0f;
    progress.health = MaxHealthOf(player);
  }
  // Save outside the entrance, since dungeon copies are temporary.
  if (Lands()[player.land].dungeon) {
    const Gate& out = WayOut(player.land);
    const Place outside = Arrival(out, 0.0f);
    progress.x = outside.x;
    progress.z = outside.z;
    progress.land = out.to;
  }
  // Save Campus Martius players at the position they came from.
  if (player.fights_at != 0) {
    progress.health = HealthOffTheField(player, progress.health);
  }
  if (Lands()[player.land].battle && back != nullptr) {
    progress.land = back->land;
    progress.x = back->x;
    progress.z = back->z;
  }
  return progress;
}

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

void Server::SetCampus(std::optional<CampusListing> campus) {
  const int64_t now = UnixMs() / 1000;
  const bool was_open = closes() > now;
  campus_ = std::move(campus);
  if (was_open || !campus_ || campus_->closes <= now) {
    return;
  }
  std::cout << "Campus Martius is open, at " << campus_->host << ":"
            << campus_->port << std::endl;
  const uint64_t minutes = (campus_->closes - now + 59) / 60;
  const uint64_t lobby =
      campus_->fights > now ? (campus_->fights - now + 59) / 60 : 0;
  const Sentence open =
      lobby > 0
          ? MsgN(
                "The lobbies of Campus Martius are open for $0 minute, and "
                "its fight starts after them. Each faction's herald in the "
                "Meadows sends its own there.",
                "The lobbies of Campus Martius are open for $0 minutes, and "
                "its fight starts after them. Each faction's herald in the "
                "Meadows sends its own there.",
                lobby, lobby)
          : MsgN(
                "Campus Martius is open for $0 minute. Each faction's herald "
                "in the Meadows sends its own there.",
                "Campus Martius is open for $0 minutes. Each faction's herald "
                "in the Meadows sends its own there.",
                minutes, minutes);
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      if (player.faction != 0 && leases_.contains(id)) {
        Notify(id, open);
      }
    }
  }
}

void Server::SetHome(std::optional<protocol::WorldListing> home) {
  home_ = std::move(home);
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
            const absl::Status gone = copies_.GoThrough(*id, input.through());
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
        std::cout << "nanommo server: player " << *id
                  << " stopped reading, so the server let them go" << std::endl;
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
      std::cerr << "couldn't redeem a token: " << id.status() << TraceField()
                << "\n";
      span.SetError(id.status().ToString());
    } else {
      std::cout << "refused a client: unknown token, or already playing"
                << TraceField() << std::endl;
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
      std::cout << "refused player " << *id << ": " << lease.status().message()
                << TraceField() << std::endl;
      span.SetAttribute("nanommo.refused", lease.status().message());
    } else {
      std::cerr << "couldn't lease player " << *id << ": " << lease.status()
                << TraceField() << "\n";
      span.SetError(lease.status().ToString());
    }
    session.Close();
    return 0;
  }
  absl::StatusOr<Player> player = players_.Load(name_, *id);
  if (!player.ok()) {
    std::cerr << "couldn't load player " << *id << ": " << player.status()
              << TraceField() << "\n";
    span.SetError(player.status().ToString());
    players_.Release(name_, *id, *lease).IgnoreError();
    session.Close();
    return 0;
  }
  if (battles_ != nullptr) {
    const std::optional<Place> base =
        BaseOf(copies_.content().campus, player->faction);
    if (!base) {
      std::cout << "refused player " << *id << ": sworn to no faction"
                << TraceField() << std::endl;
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
    std::cerr << "couldn't load player " << *id
              << "'s guild: " << membership.status() << TraceField() << "\n";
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
  std::cout << player->name << " joined, as player " << *id << ", with lease "
            << *lease << TraceField() << std::endl;
  return *id;
}

void Server::Leave(uint32_t id) {
  std::cout << WorldOf(id)->players().at(id).name << " left" << std::endl;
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
      std::cerr << "couldn't release player " << id << "'s lease: " << released
                << "\n";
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

void Server::Say(uint32_t id, const std::string& text, const items::Stack& link,
                 bool mark) {
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    metrics_.AddChatLine("refused");
    Refuse(id, Msg("You're talking too fast, so nobody heard that."));
    return;
  }
  const std::optional<std::string> clean = CleanChat(text);
  const std::optional<items::Stack> linked = Linked(id, link);
  if (!clean || !linked) {
    metrics_.AddChatLine("refused");
    return;
  }
  metrics_.AddChatLine("said");
  protocol::Chat* line = chat_.add_chat();
  line->set_name(WorldOf(id)->players().at(id).name);
  line->set_text(*clean);
  if (linked->item() != 0) {
    *line->mutable_item() = *linked;
  }
  if (mark) {
    Mark(id, *line);
  }
  line->set_at(UnixMs() / 1000);
  std::cout << line->name() << ": " << line->text() << std::endl;
  if (chat_log_ != nullptr) {
    if (const absl::Status kept = chat_log_->Keep(name_, *line); !kept.ok()) {
      std::cerr << "couldn't keep a line of chat: " << kept << "\n";
    }
  }
}

void Server::Whisper(uint32_t id, const protocol::Whisper& whisper,
                     const items::Stack& link, bool mark) {
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    metrics_.AddChatLine("refused");
    Refuse(id, Msg("You're talking too fast, so nobody heard that."));
    return;
  }
  const std::optional<std::string> clean = CleanChat(whisper.text());
  const std::optional<items::Stack> linked = Linked(id, link);
  if (!clean || !linked) {
    metrics_.AddChatLine("refused");
    return;
  }
  const uint32_t heard = PlayerNamed(whisper.name());
  if (heard == 0) {
    const absl::StatusOr<std::string> named =
        chat_log_ != nullptr ? players_.NameOf(name_, whisper.name())
                             : absl::NotFoundError("no chat log");
    if (!named.ok()) {
      metrics_.AddChatLine("refused");
      Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)),
             protocol::CHANNEL_WHISPER);
      return;
    }
    protocol::Chat line;
    line.set_name(WorldOf(id)->players().at(id).name);
    line.set_text(*clean);
    line.set_channel(protocol::CHANNEL_WHISPER);
    line.set_at(UnixMs() / 1000);
    if (linked->item() != 0) {
      *line.mutable_item() = *linked;
    }
    if (mark) {
      Mark(id, line);
    }
    if (const absl::Status waits = chat_log_->Wait(name_, *named, line);
        !waits.ok()) {
      std::cerr << "couldn't keep a whisper: " << waits << "\n";
      Refuse(id, Msg("That didn't work. Try again."));
      return;
    }
    metrics_.AddChatLine("whispered");
    protocol::World said;
    *said.add_chat() = line;
    said.mutable_chat(0)->set_to(*named);
    sessions_.at(id)->Send(Frame(said));
    Notify(id,
           Msg("$0 is offline, and reads your whisper on logging in, within a "
               "day.",
               Name(*named)),
           protocol::CHANNEL_WHISPER);
    std::cout << line.name() << " whispered to " << *named << ", offline"
              << std::endl;
    return;
  }
  metrics_.AddChatLine("whispered");
  const std::string& from = WorldOf(id)->players().at(id).name;
  const std::string& to = WorldOf(heard)->players().at(heard).name;
  protocol::World said;
  protocol::Chat* line = said.add_chat();
  line->set_name(from);
  line->set_text(*clean);
  line->set_channel(protocol::CHANNEL_WHISPER);
  if (linked->item() != 0) {
    *line->mutable_item() = *linked;
  }
  if (mark) {
    Mark(id, *line);
  }
  sessions_.at(heard)->Send(Frame(said));
  line->set_to(to);
  sessions_.at(id)->Send(Frame(said));
  // Log the names but not the text, since whispers are private.
  std::cout << from << " whispered to " << to << std::endl;
}

void Server::SayNearby(uint32_t id, const std::string& text,
                       const items::Stack& link, bool mark) {
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    metrics_.AddChatLine("refused");
    Refuse(id, Msg("You're talking too fast, so nobody heard that."));
    return;
  }
  const std::optional<std::string> clean = CleanChat(text);
  const std::optional<items::Stack> linked = Linked(id, link);
  if (!clean || !linked) {
    metrics_.AddChatLine("refused");
    return;
  }
  metrics_.AddChatLine("nearby");
  protocol::World said;
  protocol::Chat* line = said.add_chat();
  line->set_name(WorldOf(id)->players().at(id).name);
  line->set_text(*clean);
  line->set_channel(protocol::CHANNEL_NEARBY);
  if (linked->item() != 0) {
    *line->mutable_item() = *linked;
  }
  if (mark) {
    Mark(id, *line);
  }
  std::cout << "(nearby) " << line->name() << ": " << line->text() << std::endl;
  SendNearby(id, said);
}

void Server::Mark(uint32_t id, protocol::Chat& line) {
  const Player& player = WorldOf(id)->players().at(id);
  protocol::Mark* mark = line.mutable_mark();
  mark->set_land(static_cast<uint32_t>(player.land));
  mark->set_x(player.x.metres());
  mark->set_z(player.z.metres());
}

void Server::Emote(uint32_t id, uint32_t emote) {
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const absl::StatusOr<Sentence> struck = WorldOf(id)->Emote(id, emote);
  if (!struck.ok()) {
    Refuse(id, SentenceOf(struck.status()));
    return;
  }
  protocol::World told;
  protocol::Chat* line = told.add_chat();
  *line->mutable_message() = struck->message;
  line->set_channel(protocol::CHANNEL_NEARBY);
  std::cout << "(nearby) " << struck->english << std::endl;
  SendNearby(id, told);
}

void Server::Roll(uint32_t id, uint32_t most) {
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const absl::StatusOr<Sentence> rolled = WorldOf(id)->Roll(id, most);
  if (!rolled.ok()) {
    Refuse(id, SentenceOf(rolled.status()));
    return;
  }
  metrics_.AddChatLine("rolled");
  protocol::World told;
  protocol::Chat* line = told.add_chat();
  *line->mutable_message() = rolled->message;
  line->set_channel(protocol::CHANNEL_NEARBY);
  std::cout << "(nearby) " << rolled->english << std::endl;
  SendNearby(id, told);
}

void Server::SendNearby(uint32_t id, const protocol::World& told) {
  const World& land = *WorldOf(id);
  const Player& from = land.players().at(id);
  const auto bytes =
      std::make_shared<const std::string>(told.SerializeAsString());
  const Cell cell = CellOf(from.x, from.z);
  for (const auto& [other, player] : land.players()) {
    if (sessions_.contains(other) && Near(CellOf(player.x, player.z), cell)) {
      metrics_.AddBytesSent(kHeaderSize + bytes->size());
      sessions_.at(other)->Send(bytes, {});
    }
  }
}

std::optional<items::Stack> Server::Linked(uint32_t id,
                                           const items::Stack& link) {
  if (link.item() == 0) {
    return items::Stack();
  }
  const protocol::Inventory& held =
      WorldOf(id)->players().at(id).inventory.items();
  for (const auto* slots : {&held.bag(), &held.worn()}) {
    for (const auto& [slot, stack] : *slots) {
      if (stack.item() == link.item() && stack.serial() == link.serial()) {
        items::Stack shown = stack;
        shown.clear_count();
        return shown;
      }
    }
  }
  Refuse(id, Msg("You don't have that item, so nobody heard that."));
  return std::nullopt;
}

void Server::Talk(uint32_t id, const protocol::Talk& talk) {
  const World& land = *WorldOf(id);
  const Player& player = land.players().at(id);
  // NPC ids are per land.
  const auto found = land.npcs().find(talk.npc());
  if (found == land.npcs().end() || !found->second.talks) {
    metrics_.AddStory("refused");
    return;
  }
  const Npc& npc = found->second;
  if (!land.Reaches(At(player), At(npc), World::kTalkReach)) {
    metrics_.AddStory("refused");
    Refuse(id, Msg("You're too far away to talk to the $0.", Of(npc)));
    return;
  }
  const std::optional<std::string> words = CleanChat(talk.words());
  const std::optional<std::string> prompt =
      words ? StoryPrompt(*words) : std::nullopt;
  if (!words || !prompt) {
    metrics_.AddStory("refused");
    return;
  }
  const auto asked = std::chrono::steady_clock::now();
  if (!limits_.at(id).story.Take(asked)) {
    metrics_.AddStory("refused");
    // Translators: $0 is an NPC who tells stories.
    Refuse(id, Msg("The $0 needs a moment before the next story.", Of(npc)));
    return;
  }
  std::cout << player.name << " asked the " << npc.name
            << " for a story: " << *words << std::endl;
  storyteller_.Tell(*prompt, [this, id, asked, kind = npc.kind](
                                 const absl::StatusOr<std::string>& story) {
    // Clients translate the NPC's name. The story stays in English.
    protocol::World told;
    if (story.ok()) {
      metrics_.AddStory("told");
      metrics_.ObserveStory(std::chrono::steady_clock::now() - asked);
      for (const std::string& line : StoryLines(*story)) {
        if (const std::optional<std::string> clean = CleanChat(line)) {
          protocol::Chat* said = told.add_chat();
          said->set_npc(kind);
          said->set_text(*clean);
        }
      }
    } else {
      metrics_.AddStory("failed");
      std::cerr << "no story for player " << id << ": " << story.status()
                << "\n";
      protocol::Chat* said = told.add_chat();
      said->set_npc(kind);
      *said->mutable_message() =
          Msg("I can't think of a story right now.").message;
    }
    // The player may have disconnected during inference.
    const auto session = sessions_.find(id);
    if (session == sessions_.end()) {
      return;
    }
    if (!told.chat().empty()) {
      session->second->Send(Frame(told));
    }
  });
}

void Server::Learn(uint32_t id, const protocol::Learn& learn) {
  World& land = *WorldOf(id);
  const absl::Status learned = land.Learn(id, learn.npc(), learn.skill());
  if (!learned.ok()) {
    Refuse(id, SentenceOf(learned));
    return;
  }
  std::cout << land.players().at(id).name << " learned skill " << learn.skill()
            << std::endl;
}

void Server::Buy(uint32_t id, const protocol::Buy& buy) {
  World& land = *WorldOf(id);
  const absl::Status bought = land.Buy(id, buy.npc(), buy.item());
  if (!bought.ok()) {
    Refuse(id, SentenceOf(bought));
    return;
  }
  std::cout << land.players().at(id).name << " bought item " << buy.item()
            << std::endl;
}

void Server::TakeQuest(uint32_t id, const protocol::Quest& quest) {
  World& land = *WorldOf(id);
  const absl::Status taken = land.TakeQuest(id, quest.npc(), quest.quest());
  if (!taken.ok()) {
    Refuse(id, SentenceOf(taken));
    return;
  }
  std::cout << land.players().at(id).name << " took quest " << quest.quest()
            << std::endl;
}

void Server::Hear(uint32_t id, const protocol::Quest& quest) {
  World& land = *WorldOf(id);
  const absl::Status heard = land.Hear(id, quest.npc(), quest.quest());
  if (!heard.ok()) {
    Refuse(id, SentenceOf(heard));
    return;
  }
  const Player& player = land.players().at(id);
  std::cout << player.name << " met the " << land.npcs().at(quest.npc()).name
            << " for quest " << quest.quest() << std::endl;
}

void Server::TurnIn(uint32_t id, const protocol::Quest& quest) {
  World& land = *WorldOf(id);
  const absl::Status turned = land.TurnIn(id, quest.npc(), quest.quest());
  if (!turned.ok()) {
    Refuse(id, SentenceOf(turned));
    return;
  }
  std::cout << land.players().at(id).name << " turned in quest "
            << quest.quest() << std::endl;
}

void Server::GiveUp(uint32_t id, uint32_t quest) {
  World& land = *WorldOf(id);
  const absl::Status given_up = land.GiveUp(id, quest);
  if (!given_up.ok()) {
    Refuse(id, SentenceOf(given_up));
    return;
  }
  std::cout << land.players().at(id).name << " gave up quest " << quest
            << std::endl;
}

bool Server::GameMaster(uint32_t id) {
  const World* land = WorldOf(id);
  return land != nullptr && game_masters_.contains(land->players().at(id).name);
}

void Server::Teleport(uint32_t id, const protocol::Position& to) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  const absl::Status moved = land.Teleport(id, FromProtocol(to));
  if (!moved.ok()) {
    Refuse(id, SentenceOf(moved));
  }
}

void Server::Summon(uint32_t id, const protocol::Summon& summon) {
  if (!GameMaster(id)) {
    return;
  }
  const uint32_t summoned = PlayerNamed(summon.name());
  const uint32_t to = summon.to().empty() ? id : PlayerNamed(summon.to());
  if (summoned == 0 || to == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  if (const absl::Status moved = copies_.Summon(summoned, to); !moved.ok()) {
    Refuse(id, SentenceOf(moved));
    return;
  }
  const std::string& summoned_name =
      WorldOf(summoned)->players().at(summoned).name;
  Notify(id, Msg("You've summoned $0.", Name(summoned_name)));
  std::cout << WorldOf(id)->players().at(id).name << " summoned "
            << summoned_name << " to " << WorldOf(to)->players().at(to).name
            << std::endl;
}

void Server::SideWith(uint32_t id, const protocol::Side& side) {
  if (!GameMaster(id)) {
    return;
  }
  const uint32_t sided = PlayerNamed(side.name());
  const uint32_t with = PlayerNamed(side.with());
  if (sided == 0 || (with == 0 && side.faction() == 0)) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const uint32_t theirs = side.faction() != 0
                              ? side.faction()
                              : WorldOf(with)->players().at(with).faction;
  const auto faction = copies_.content().factions.find(theirs);
  if (faction == copies_.content().factions.end()) {
    Refuse(id, Msg("$0 isn't sworn to a faction.", Name(side.with())));
    return;
  }
  World& land = *WorldOf(sided);
  land.Swear(sided, faction->second);
  const std::string& sided_name = land.players().at(sided).name;
  Notify(id,
         Msg("You've sworn $0 to $1.", Name(sided_name), Of(faction->second)));
  std::cout << sided_name << " joined faction " << theirs << std::endl;
}

void Server::Vanish(uint32_t id) {
  if (!GameMaster(id)) {
    return;
  }
  WorldOf(id)->Vanish(id);
}

void Server::Shield(uint32_t id) {
  if (!GameMaster(id)) {
    return;
  }
  WorldOf(id)->Shield(id);
}

void Server::CallBattle(uint32_t id, uint32_t minutes,
                        std::optional<uint32_t> lobby) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  if (minutes == 0) {
    minutes = copies_.content().campus.minutes();
  }
  minutes = std::min<uint32_t>(minutes, 24 * 60);
  const uint32_t waits = std::min<uint32_t>(
      lobby.value_or(copies_.content().campus.lobby_minutes()), 24 * 60);
  const int64_t now = UnixMs() / 1000;
  const int64_t fights = waits > 0 ? now + int64_t{waits} * 60 : 0;
  const int64_t closes = now + int64_t{waits + minutes} * 60;
  if (caller_ == nullptr || !caller_->Call(name_, closes, fights).ok()) {
    Refuse(id, Msg("That didn't work. Try again."));
    return;
  }
  if (waits == 0) {
    Notify(id, MsgN("You've called Campus Martius open for $0 minute.",
                    "You've called Campus Martius open for $0 minutes.",
                    minutes, minutes));
  } else {
    Notify(id, Msg("You've called the lobbies of Campus Martius open for $0, "
                   "and its fight for $1 after them.",
                   MsgN("$0 minute", "$0 minutes", waits, waits),
                   MsgN("$0 minute", "$0 minutes", minutes, minutes)));
  }
  std::cout << land.players().at(id).name << " called Campus Martius open for "
            << waits << " minutes of lobbies and " << minutes
            << " minutes of fighting" << std::endl;
}

void Server::SetTime(uint32_t id, const protocol::SetTime& time) {
  if (!GameMaster(id)) {
    return;
  }
  Pin(skies_[copies_.Of(id)->land], time);
}

void Server::SetWeather(uint32_t id, const protocol::SetWeather& weather) {
  if (!GameMaster(id)) {
    return;
  }
  Pin(skies_[copies_.Of(id)->land], weather);
}

void Server::GiveItem(uint32_t id, const protocol::Give& give) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  const absl::Status given = land.GiveItem(id, give.item(), give.count());
  if (!given.ok()) {
    Refuse(id, SentenceOf(given));
    return;
  }
  std::cout << land.players().at(id).name << " gave themself "
            << std::max(give.count(), 1u) << " of item " << give.item()
            << std::endl;
}

void Server::GiveGold(uint32_t id, uint32_t gold) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  const absl::Status given = land.GiveGold(id, gold);
  if (!given.ok()) {
    Refuse(id, SentenceOf(given));
    return;
  }
  std::cout << land.players().at(id).name << " gave themself " << gold
            << " gold" << std::endl;
}

void Server::Teach(uint32_t id, const std::string& skill) {
  if (!GameMaster(id)) {
    return;
  }
  World& land = *WorldOf(id);
  const absl::Status taught = land.Teach(id, skill);
  if (!taught.ok()) {
    Refuse(id, SentenceOf(taught));
    return;
  }
  std::cout << land.players().at(id).name << " taught themself skill " << skill
            << std::endl;
}

uint32_t Server::PlayerNamed(std::string_view name) const {
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      if (absl::EqualsIgnoreCase(player.name, name)) {
        return id;
      }
    }
  }
  return 0;
}

void Server::KickOut(uint32_t id, const std::string& name) {
  if (!GameMaster(id)) {
    return;
  }
  const uint32_t kicked = PlayerNamed(name);
  if (kicked == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const std::string& kicked_name = WorldOf(kicked)->players().at(kicked).name;
  Notify(id,
         Msg("You've kicked $0 out of $1.", Name(kicked_name), Name(name_)));
  std::cout << WorldOf(id)->players().at(id).name << " kicked " << kicked_name
            << std::endl;
  sessions_.at(kicked)->Close();
}

void Server::Mute(uint32_t id, const protocol::Mute& mute) {
  if (!GameMaster(id)) {
    return;
  }
  const uint32_t muted = PlayerNamed(mute.name());
  if (muted == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const uint32_t minutes = std::clamp<uint32_t>(mute.minutes(), 1, 24 * 60);
  mutes_[muted] =
      std::chrono::steady_clock::now() + std::chrono::minutes(minutes);
  const std::string& muted_name = WorldOf(muted)->players().at(muted).name;
  Notify(id, MsgN("You've muted $0 for $1 minute.",
                  "You've muted $0 for $1 minutes.", minutes, Name(muted_name),
                  minutes));
  std::cout << WorldOf(id)->players().at(id).name << " muted " << muted_name
            << " for " << minutes << " minutes" << std::endl;
}

bool Server::Muted(uint32_t id) {
  const auto mute = mutes_.find(id);
  const auto now = std::chrono::steady_clock::now();
  if (mute == mutes_.end() || mute->second <= now) {
    return false;
  }
  const auto minutes =
      std::chrono::ceil<std::chrono::minutes>(mute->second - now).count();
  metrics_.AddChatLine("refused");
  Refuse(id, MsgN("You're muted for $0 more minute.",
                  "You're muted for $0 more minutes.", minutes, minutes));
  return true;
}

void Server::Ban(uint32_t id, const std::string& name, bool banned) {
  if (!GameMaster(id)) {
    return;
  }
  if (const absl::Status done = players_.Ban(name_, name, banned); !done.ok()) {
    Refuse(id, done);
    return;
  }
  Notify(id, banned ? Msg("You've banned $0.", Name(name))
                    : Msg("You've lifted the ban on $0.", Name(name)));
  std::cout << WorldOf(id)->players().at(id).name
            << (banned ? " banned " : " lifted the ban on ") << name
            << std::endl;
  if (const uint32_t player = PlayerNamed(name); banned && player != 0) {
    sessions_.at(player)->Close();
  }
}

void Server::Report(uint32_t id, const protocol::Report& report) {
  if (!limits_.at(id).report.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const std::optional<std::string> reason = CleanChat(report.reason());
  if (!reason) {
    Refuse(id, Msg("A report needs a name, then what they did."));
    return;
  }
  if (const absl::Status kept =
          players_.Report(name_, id, report.name(), *reason);
      !kept.ok()) {
    Refuse(id, kept);
    return;
  }
  Notify(id,
         Msg("You've reported $0 to the game masters.", Name(report.name())));
  std::cout << WorldOf(id)->players().at(id).name << " reported "
            << report.name() << ": " << *reason << std::endl;
}

void Server::Enlist(uint32_t id, uint32_t npc) {
  World& land = *WorldOf(id);
  const absl::Status sworn = land.Enlist(id, npc);
  if (!sworn.ok()) {
    Refuse(id, SentenceOf(sworn));
    return;
  }
  const Player& player = land.players().at(id);
  std::cout << player.name << " joined faction " << player.faction << std::endl;
}

void Server::March(uint32_t id, uint32_t npc) {
  World& land = *WorldOf(id);
  if (const absl::Status may = land.MayMarch(id, npc); !may.ok()) {
    Refuse(id, SentenceOf(may));
    return;
  }
  const std::optional<CampusListing> campus = campus_;
  const int64_t now = UnixMs() / 1000;
  if (!campus || campus->closes <= now) {
    Refuse(id, Msg("Campus Martius is closed."));
    return;
  }
  if (campus->fights > now && campus->fights - now <= kLastMinute) {
    Refuse(id, Msg("The lobbies of Campus Martius close in under a minute."));
    return;
  }
  if (campus->closes - now <= kLastMinute) {
    Refuse(id, Msg("Campus Martius closes in under a minute."));
    return;
  }
  // Cancels the trade and the duel, which notifies the other player.
  land.CancelTrade(id);
  const Player& player = land.players().at(id);
  if (const uint32_t other = land.CallOffDuel(id); other != 0) {
    Notify(other, Msg("$0 has gone, so the duel's off.", Name(player.name)));
  }
  if (Move({id}, campus->host, campus->port) == 1) {
    std::cout << player.name << " went to Campus Martius" << std::endl;
  }
}

int Server::Move(const std::vector<uint32_t>& ids, const std::string& host,
                 uint16_t port) {
  if (!Save(ids).ok()) {
    return 0;
  }
  // Tokens before leases, so a failure leaves the players here.
  std::map<uint32_t, std::string> tokens;
  std::map<uint32_t, std::string> leases;
  for (const uint32_t id : ids) {
    const auto lease = leases_.find(id);
    if (lease == leases_.end()) {
      continue;
    }
    absl::StatusOr<std::string> token = tokens_.Issue(id);
    if (!token.ok()) {
      std::cerr << "couldn't move player " << id << ": " << token.status()
                << "\n";
      continue;
    }
    tokens[id] = *std::move(token);
    leases[id] = lease->second;
  }
  // The next instance rejects a Hello while the lease names this one.
  const absl::StatusOr<std::set<uint32_t>> passed =
      players_.Pass(name_, leases, InstanceId({.name = name_, .port = port}));
  if (!passed.ok()) {
    std::cerr << "couldn't pass the leases on: " << passed.status() << "\n";
    return 0;
  }
  int told = 0;
  for (const auto& [id, token] : tokens) {
    if (!passed->contains(id)) {
      std::cerr << "couldn't move player " << id
                << ": their lease isn't this instance's\n";
      continue;
    }
    // Held by the next instance now, so Leave must not release it.
    leases_.erase(id);
    protocol::World move;
    move.mutable_move()->set_host(host);
    move.mutable_move()->set_port(port);
    move.mutable_move()->set_token(token);
    sessions_.at(id)->Send(Frame(move));
    ++told;
  }
  return told;
}

const Return* Server::ReturnOf(uint32_t id) const {
  const auto back = returns_.find(id);
  return back != returns_.end() ? &back->second : nullptr;
}

void Server::Item(uint32_t id, const protocol::ItemAction& action) {
  // The next instance has already loaded the bag.
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).item.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're moving things too fast."));
    return;
  }
  const absl::Status done = DoItem(*WorldOf(id), id, action);
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Trade(uint32_t id, const protocol::TradeAction& action) {
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).item.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're moving things too fast."));
    return;
  }
  World& land = *WorldOf(id);
  absl::Status done;
  switch (action.action_case()) {
    case protocol::TradeAction::kAsk:
      done = land.AskToTrade(id, action.ask());
      break;
    case protocol::TradeAction::kOffer:
      done = land.OfferToTrade(id, action.offer());
      break;
    case protocol::TradeAction::kReady: {
      const absl::Time asked = absl::Now();
      const protocol::Trade offers = land.TradeOf(id);
      const absl::StatusOr<uint32_t> traded =
          land.ReadyToTrade(id, action.ready(), action.revision());
      done = traded.status();
      // Save both bags in one transaction before confirming.
      if (traded.value_or(0) == 0) {
        break;
      }
      // The saver continues this trace up to MySQL.
      Span span = StartSpan("trade", SpanKind::kServer, SpanContext(), asked);
      const Traded record{.id = RandomHex(),
                          .player = id,
                          .player_gave = offers.yours(),
                          .partner = *traded,
                          .partner_gave = offers.theirs()};
      span.SetAttribute("nanommo.trade", record.id);
      span.SetAttribute("nanommo.player", id);
      span.SetAttribute("nanommo.partner", *traded);
      // Disconnect both on a failed save, or the items would be duplicated.
      const absl::StatusOr<std::set<uint32_t>> lost =
          Save({id, *traded}, record);
      if (!lost.ok() || !lost->empty()) {
        span.SetError(lost.ok()
                          ? "a side's lease isn't this instance's any more"
                          : lost.status().ToString());
        // Dropped without saving. Both reload their last state from Redis.
        const std::string name = land.players().at(id).name;
        const std::string partner = land.players().at(*traded).name;
        Drop(id, "trade",
             absl::StrCat("their trade with ", partner, " couldn't be saved"));
        Drop(*traded, "trade",
             absl::StrCat("their trade with ", name, " couldn't be saved"));
        return;
      }
      break;
    }
    case protocol::TradeAction::kCancel:
      land.CancelTrade(id);
      break;
    case protocol::TradeAction::ACTION_NOT_SET:
      return;
  }
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Duel(uint32_t id, const protocol::DuelAction& action) {
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).duel.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're asking for duels too fast."));
    return;
  }
  World& land = *WorldOf(id);
  absl::Status done;
  switch (action.action_case()) {
    case protocol::DuelAction::kAsk:
      done = land.AskToDuel(id, action.ask());
      break;
    case protocol::DuelAction::kAccept:
      done = land.AnswerDuel(id, true);
      break;
    case protocol::DuelAction::kDecline:
      done = land.AnswerDuel(id, false);
      break;
    case protocol::DuelAction::kYield:
      done = land.Yield(id);
      break;
    case protocol::DuelAction::ACTION_NOT_SET:
      return;
  }
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Craft(uint32_t id, const protocol::CraftAction& action) {
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).craft.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're crafting too fast."));
    return;
  }
  const absl::Status done = DoCraft(*WorldOf(id), id, action);
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Fish(uint32_t id, const protocol::FishAction& action) {
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).craft.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're fishing too fast."));
    return;
  }
  const absl::Status done = DoFish(*WorldOf(id), id, action);
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Guild(uint32_t id, const protocol::GuildAction& action,
                   const items::Stack& link, bool mark) {
  if (handing_over_) {
    return;
  }
  // Guild chat has a separate limit and doesn't touch MySQL.
  if (action.has_say()) {
    GuildSay(id, action.say(), link, mark);
    return;
  }
  if (!limits_.at(id).guild.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  switch (action.action_case()) {
    case protocol::GuildAction::kCreate:
      Found(id, action.create());
      break;
    case protocol::GuildAction::kInvite:
      Ask(id, action.invite());
      break;
    case protocol::GuildAction::kAccept:
      Join(id);
      break;
    case protocol::GuildAction::kDecline:
      if (const absl::Status declined = guilds_.Decline(id); !declined.ok()) {
        Refuse(id, declined);
      }
      break;
    case protocol::GuildAction::kLeave:
      QuitGuild(id);
      break;
    case protocol::GuildAction::kPromote:
      SetRank(id, action.promote(), protocol::RANK_OFFICER);
      break;
    case protocol::GuildAction::kDemote:
      SetRank(id, action.demote(), protocol::RANK_MEMBER);
      break;
    case protocol::GuildAction::kKick:
      Kick(id, action.kick());
      break;
    case protocol::GuildAction::kDisband:
      Disband(id);
      break;
    case protocol::GuildAction::kWar:
      AskToWar(id, action.war());
      break;
    case protocol::GuildAction::kSay:
    case protocol::GuildAction::ACTION_NOT_SET:
      break;
  }
}

void Server::Found(uint32_t id, const std::string& name) {
  const absl::StatusOr<Membership> founded = guilds_.Create(name_, id, name);
  if (!founded.ok()) {
    Refuse(id, founded.status());
    return;
  }
  members_[id] = *founded;
  WorldOf(id)->SetGuild(id, founded->guild);
  guild_news_.insert(id);
  std::cout << WorldOf(id)->players().at(id).name << " founded "
            << founded->name << std::endl;
}

void Server::Ask(uint32_t id, const std::string& name) {
  const uint32_t asked = PlayerNamed(name);
  if (asked == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const std::string& asked_name = WorldOf(asked)->players().at(asked).name;
  if (members_.contains(asked)) {
    Refuse(id, Msg("$0 is in a guild already.", Name(asked_name)));
    return;
  }
  const absl::StatusOr<Membership> guild = guilds_.Invite(id, asked);
  if (!guild.ok()) {
    Refuse(id, guild.status());
    return;
  }
  protocol::World question;
  question.mutable_invite()->set_guild(guild->name);
  question.mutable_invite()->set_from(WorldOf(id)->players().at(id).name);
  sessions_.at(asked)->Send(Frame(question));
  Notify(id,
         Msg("You asked $0 to join $1.", Name(asked_name), Name(guild->name)));
}

void Server::Join(uint32_t id) {
  const absl::StatusOr<Membership> joined = guilds_.Accept(id);
  if (!joined.ok()) {
    Refuse(id, joined.status());
    return;
  }
  members_[id] = *joined;
  WorldOf(id)->SetGuild(id, joined->guild);
  RefreshGuild(joined->guild);
  TellGuild(joined->guild,
            Msg("$0 joined $1.", Name(WorldOf(id)->players().at(id).name),
                Name(joined->name)));
}

void Server::QuitGuild(uint32_t id) {
  const absl::StatusOr<Left> left = guilds_.Leave(id);
  if (!left.ok()) {
    Refuse(id, left.status());
    return;
  }
  members_.erase(id);
  WorldOf(id)->SetGuild(id, 0);
  guild_news_.insert(id);
  RefreshGuild(left->guild);
  const Part who = Name(WorldOf(id)->players().at(id).name);
  const Part guild = Name(left->name);
  if (left->successor != 0) {
    if (const auto next = members_.find(left->successor);
        next != members_.end()) {
      next->second.rank = protocol::RANK_LEADER;
      guild_news_.insert(left->successor);
    }
    // Translators: $2 is who leads the guild after them.
    TellGuild(left->guild, Msg("$0 left $1. $2 leads it now.", who, guild,
                               Name(left->successor_name)));
  } else {
    TellGuild(left->guild, Msg("$0 left $1.", who, guild));
  }
  Notify(id, left->ended
                 ? Msg("You were the last in $0, so it's no more.", guild)
                 : Msg("You left $0.", guild));
}

void Server::SetRank(uint32_t id, uint32_t player, protocol::Rank rank) {
  const absl::StatusOr<Changed> changed = guilds_.SetRank(id, player, rank);
  if (!changed.ok()) {
    Refuse(id, changed.status());
    return;
  }
  if (const auto member = members_.find(player); member != members_.end()) {
    member->second.rank = rank;
  }
  RefreshGuild(changed->guild);
  const Part who = Name(changed->player_name);
  TellGuild(changed->guild, rank == protocol::RANK_OFFICER
                                ? Msg("$0 is an officer now.", who)
                                : Msg("$0 is a member now.", who));
}

void Server::Kick(uint32_t id, uint32_t player) {
  const absl::StatusOr<Changed> kicked = guilds_.Kick(id, player);
  if (!kicked.ok()) {
    Refuse(id, kicked.status());
    return;
  }
  if (members_.erase(player) > 0) {
    WorldOf(player)->SetGuild(player, 0);
    guild_news_.insert(player);
    Notify(player, Msg("You were removed from $0.", Name(kicked->guild_name)));
  }
  RefreshGuild(kicked->guild);
  TellGuild(
      kicked->guild,
      Msg("$0 removed $1 from $2.", Name(WorldOf(id)->players().at(id).name),
          Name(kicked->player_name), Name(kicked->guild_name)));
}

void Server::Disband(uint32_t id) {
  const absl::StatusOr<Membership> ended = guilds_.Disband(id);
  if (!ended.ok()) {
    Refuse(id, ended.status());
    return;
  }
  TellGuild(ended->guild,
            Msg("$0 disbanded $1.", Name(WorldOf(id)->players().at(id).name),
                Name(ended->name)));
  std::erase_if(members_, [&](const auto& member) {
    if (member.second.guild != ended->guild) {
      return false;
    }
    WorldOf(member.first)->SetGuild(member.first, 0);
    guild_news_.insert(member.first);
    return true;
  });
}

void Server::AskToWar(uint32_t id, const std::string& name) {
  const absl::StatusOr<War> war = guilds_.AskToWar(name_, id, name);
  if (!war.ok()) {
    Refuse(id, war.status());
    return;
  }
  if (war->id == 0) {
    // Translators: /war is the chat's command, which stays as it is, and $0
    // the guild that asks.
    TellGuild(war->challenged,
              Msg("$0 asks $1 to war. Your leader types /war $0 to say yes.",
                  Name(war->challenger_name), Name(war->challenged_name)),
              protocol::CHANNEL_GUILD);
    Notify(id, Msg("You asked $0 to war.", Name(war->challenged_name)));
    return;
  }
  std::cout << war->challenger_name << " and " << war->challenged_name
            << " went to war" << std::endl;
  wars_.push_back(*war);
  copies_.SetWars(wars_);
  const uint64_t minutes = Guilds::kWarLength.count();
  const Sentence news =
      MsgN("$0 and $1 are at war, for $2 minute.",
           "$0 and $1 are at war, for $2 minutes.", minutes,
           Name(war->challenger_name), Name(war->challenged_name), minutes);
  for (const uint32_t guild : {war->challenger, war->challenged}) {
    TellGuild(guild, news, protocol::CHANNEL_GUILD);
    RefreshGuild(guild);
  }
}

void Server::ReadWars() {
  ZoneScoped;
  const auto now = std::chrono::steady_clock::now();
  if (now - wars_read_ < kReadWarsEvery) {
    return;
  }
  wars_read_ = now;
  absl::StatusOr<std::vector<War>> read = guilds_.Wars(name_);
  if (!read.ok()) {
    std::cerr << "couldn't read the wars: " << read.status() << "\n";
    return;
  }
  // Wars no longer in MySQL have ended.
  for (const War& war : wars_) {
    if (std::ranges::find(*read, war.id, &War::id) != read->end()) {
      continue;
    }
    const Sentence news =
        Msg("The war between $0 and $1 is over.", Name(war.challenger_name),
            Name(war.challenged_name));
    for (const uint32_t guild : {war.challenger, war.challenged}) {
      TellGuild(guild, news, protocol::CHANNEL_GUILD);
      RefreshGuild(guild);
    }
  }
  for (const War& war : *read) {
    const auto before = std::ranges::find(wars_, war.id, &War::id);
    if (before == wars_.end() ||
        before->challenger_kills != war.challenger_kills ||
        before->challenged_kills != war.challenged_kills) {
      RefreshGuild(war.challenger);
      RefreshGuild(war.challenged);
    }
  }
  wars_ = *std::move(read);
  copies_.SetWars(wars_);
}

void Server::Claim(std::set<uint32_t> ids) {
  if (deliveries_ == nullptr || ids.empty()) {
    return;
  }
  deliveries_->Claim(
      std::move(ids),
      [this](const absl::StatusOr<std::vector<Delivery>>& claimed) {
        if (!claimed.ok()) {
          std::cerr << "couldn't claim deliveries: " << claimed.status()
                    << "\n";
          return;
        }
        for (const Delivery& delivery : *claimed) {
          Deliver(delivery);
        }
      });
}

void Server::Deliver(const Delivery& delivery) {
  const uint32_t id = delivery.player;
  World* land = leases_.contains(id) && !handing_over_ ? WorldOf(id) : nullptr;
  if (land == nullptr) {
    deliveries_->Return(delivery.id, false);
    return;
  }
  const absl::Status handed =
      land->Deliver(id, delivery.item, delivery.count, delivery.price);
  if (handed.ok()) {
    std::cout << land->players().at(id).name << " got delivery " << delivery.id
              << std::endl;
    waiting_.erase(delivery.id);
    return;
  }
  const bool waits = absl::IsResourceExhausted(handed);
  if (!waits) {
    Refuse(id, SentenceOf(handed));
  } else if (waiting_.insert(delivery.id).second) {
    Notify(id, SentenceOf(handed));
  }
  deliveries_->Return(delivery.id, !waits);
}

void Server::TellKills(const std::vector<WarKill>& kills) {
  for (const WarKill& kill : kills) {
    const Sentence news =
        Msg("$0 killed $1.",
            Name(WorldOf(kill.killer)->players().at(kill.killer).name),
            Name(WorldOf(kill.victim)->players().at(kill.victim).name));
    std::cout << news.english << std::endl;
    // Players are anonymous in a battle.
    if (Lands()[WorldOf(kill.victim)->players().at(kill.victim).land].battle) {
      continue;
    }
    TellGuild(kill.guild, news, protocol::CHANNEL_GUILD);
    if (const War* war = WarOf(kill.guild); war != nullptr) {
      TellGuild(war->Against(kill.guild), news, protocol::CHANNEL_GUILD);
    }
  }
}

void Server::ReadWindow() {
  ZoneScoped;
  const auto now = std::chrono::steady_clock::now();
  if (battles_ == nullptr || now - window_read_ < kReadWindowEvery) {
    return;
  }
  window_read_ = now;
  int64_t called_fights = 0;
  if (const absl::StatusOr<int64_t> called =
          battles_->Called(name_, &called_fights);
      called.ok()) {
    called_ = {.fights = called_fights, .closes = *called};
  } else {
    std::cerr << "couldn't read whether Campus Martius was called open: "
              << called.status() << "\n";
  }
  const int64_t unix_now = UnixMs() / 1000;
  const std::optional<Opening> window =
      OpeningAt(copies_.content().campus, unix_now, called_);
  const std::optional<int64_t> closes =
      window ? std::optional<int64_t>(window->closes) : std::nullopt;
  if (closes != closes_) {
    if (!closes_) {
      kills_.clear();
      fights_ = window->fights;
      copies_.ResetField(fights_ > unix_now);
    }
    closes_ = closes;
    if (closes) {
      std::cout << "Campus Martius is open until "
                << absl::FormatTime("%H:%M UTC", absl::FromUnixSeconds(*closes),
                                    absl::UTCTimeZone())
                << std::endl;
    } else {
      std::cout << "Campus Martius has closed" << std::endl;
    }
  }
  if (!closes_) {
    SendHome();
    return;
  }
  if (const Field* field = copies_.field();
      field != nullptr && field->phase() == Phase::kLobby) {
    fights_ = window->fights;
  }
  if (*closes_ - unix_now > kLastMinute) {
    warned_ = false;
  } else if (!warned_) {
    warned_ = true;
    TellEveryone(Msg("Campus Martius closes in a minute."));
  }
}

void Server::StartFight() {
  const Field* field = copies_.field();
  if (battles_ == nullptr || !closes_ || field == nullptr ||
      field->phase() != Phase::kLobby) {
    return;
  }
  if (const int64_t left = fights_ - UnixMs() / 1000; left > 0) {
    const int64_t minutes = (left + 59) / 60;
    if (minutes != told_ && (minutes % 5 == 0 || minutes == 1)) {
      told_ = minutes;
      TellEveryone(MsgN("The fight starts in $0 minute.",
                        "The fight starts in $0 minutes.", minutes, minutes));
    }
    return;
  }
  told_ = 0;
  const std::vector<uint32_t> mustered = copies_.Muster();
  TellEveryone(Msg("The lobbies have closed, and the fight has started."));
  std::cout << "Campus Martius's fight has started, with " << mustered.size()
            << " players" << std::endl;
}

void Server::SendHome() {
  std::vector<uint32_t> going;
  going.reserve(leases_.size());
  for (const auto& [id, lease] : leases_) {
    going.push_back(id);
  }
  if (going.empty()) {
    return;
  }
  TellEveryone(Closed());
  if (!home_) {
    std::cout << "no instance of " << name_ << " to send " << going.size()
              << " players back to, so they leave" << std::endl;
    for (const uint32_t id : going) {
      sessions_.at(id)->Close();
    }
    return;
  }
  const protocol::WorldListing& home = *home_;
  const int told = Move(going, home.host(), static_cast<uint16_t>(home.port()));
  std::cout << "sent " << told << " of " << going.size() << " players back to "
            << home.host() << ":" << home.port() << std::endl;
}

void Server::TellEveryone(const Sentence& said) {
  for (const auto& [id, lease] : leases_) {
    Notify(id, said);
  }
}

Sentence Server::Closed() const {
  uint32_t most = 0;
  uint32_t ahead = 0;
  bool shared = false;
  if (const Field* field = copies_.field(); field != nullptr) {
    for (const auto& [faction, score] : field->score()) {
      if (score > most) {
        most = score;
        ahead = faction;
        shared = false;
      } else if (score == most) {
        shared = true;
      }
    }
  }
  const auto faction = copies_.content().factions.find(ahead);
  if (most == 0 || faction == copies_.content().factions.end()) {
    return Msg("Campus Martius has closed.");
  }
  if (shared) {
    // Translators: $0 is the score the factions ahead have.
    return Msg(
        "Campus Martius has closed, with the lead shared, on a score of "
        "$0.",
        most);
  }
  // Translators: $0 is a faction, as "Concordia", and $1 its score.
  return Msg("Campus Martius has closed, with $0 ahead, on a score of $1.",
             Of(faction->second), most);
}

const War* Server::WarOf(uint32_t guild) const {
  const auto war = std::ranges::find_if(wars_, [guild](const War& war) {
    return war.challenger == guild || war.challenged == guild;
  });
  return war != wars_.end() ? &*war : nullptr;
}

void Server::GuildSay(uint32_t id, const std::string& text,
                      const items::Stack& link, bool mark) {
  const auto member = members_.find(id);
  if (member == members_.end()) {
    Refuse(id, Msg("You're in no guild."));
    return;
  }
  if (Muted(id)) {
    return;
  }
  if (!limits_.at(id).chat.Take(std::chrono::steady_clock::now())) {
    metrics_.AddChatLine("refused");
    Refuse(id, Msg("You're talking too fast, so nobody heard that."));
    return;
  }
  const std::optional<std::string> clean = CleanChat(text);
  const std::optional<items::Stack> linked = Linked(id, link);
  if (!clean || !linked) {
    metrics_.AddChatLine("refused");
    return;
  }
  metrics_.AddChatLine("said");
  protocol::World said;
  protocol::Chat* line = said.add_chat();
  line->set_name(WorldOf(id)->players().at(id).name);
  line->set_text(*clean);
  line->set_channel(protocol::CHANNEL_GUILD);
  if (linked->item() != 0) {
    *line->mutable_item() = *linked;
  }
  if (mark) {
    Mark(id, *line);
  }
  line->set_at(UnixMs() / 1000);
  std::cout << "[" << member->second.name << "] " << line->name() << ": "
            << line->text() << std::endl;
  if (chat_log_ != nullptr) {
    if (const absl::Status kept =
            chat_log_->Keep(name_, *line, member->second.guild);
        !kept.ok()) {
      std::cerr << "couldn't keep a line of guild chat: " << kept << "\n";
    }
  }
  const auto bytes =
      std::make_shared<const std::string>(said.SerializeAsString());
  for (const auto& [other, membership] : members_) {
    if (membership.guild == member->second.guild) {
      metrics_.AddBytesSent(kHeaderSize + bytes->size());
      sessions_.at(other)->Send(bytes, {});
    }
  }
}

void Server::RefreshGuild(uint32_t guild) {
  for (const auto& [id, membership] : members_) {
    if (membership.guild == guild) {
      guild_news_.insert(id);
    }
  }
}

void Server::SendEarlier(uint32_t id) {
  if (chat_log_ == nullptr) {
    return;
  }
  absl::StatusOr<std::vector<protocol::Chat>> earlier =
      chat_log_->Earlier(name_);
  if (const auto member = members_.find(id);
      earlier.ok() && member != members_.end()) {
    absl::StatusOr<std::vector<protocol::Chat>> guild =
        chat_log_->Earlier(name_, member->second.guild);
    if (guild.ok()) {
      earlier->insert(earlier->end(), guild->begin(), guild->end());
      std::ranges::stable_sort(*earlier, {}, &protocol::Chat::at);
    }
  }
  protocol::World told;
  if (earlier.ok()) {
    for (protocol::Chat& line : *earlier) {
      line.set_earlier(true);
      *told.add_chat() = std::move(line);
    }
  } else {
    std::cerr << "couldn't read the chat's last lines: " << earlier.status()
              << "\n";
  }
  const std::string& name = WorldOf(id)->players().at(id).name;
  const absl::StatusOr<std::vector<protocol::Chat>> waiting =
      chat_log_->TakeWaiting(name_, name);
  if (waiting.ok()) {
    for (const protocol::Chat& line : *waiting) {
      *told.add_chat() = line;
    }
  } else {
    std::cerr << "couldn't read the whispers waiting for player " << id << ": "
              << waiting.status() << "\n";
  }
  if (told.chat_size() > 0) {
    sessions_.at(id)->Send(Frame(told));
  }
}

void Server::GuildOnline(uint32_t id, bool online) {
  const auto member = members_.find(id);
  if (member == members_.end()) {
    return;
  }
  const std::string& name = WorldOf(id)->players().at(id).name;
  std::vector<std::string> others;
  for (const auto& [other, membership] : members_) {
    if (other == id || membership.guild != member->second.guild ||
        !sessions_.contains(other)) {
      continue;
    }
    others.push_back(WorldOf(other)->players().at(other).name);
    Notify(other,
           online ? Msg("$0 came online.", Name(name))
                  : Msg("$0 went offline.", Name(name)),
           protocol::CHANNEL_GUILD);
  }
  if (!online) {
    return;
  }
  std::ranges::sort(others);
  Notify(id,
         others.empty() ? Msg("Nobody else in your guild is online.")
                        : MsgN("$0 of your guild is online.",
                               "$0 of your guild are online.", others.size(),
                               Name(absl::StrJoin(others, ", "))),
         protocol::CHANNEL_GUILD);
}

void Server::TellGuild(uint32_t guild, const Sentence& news,
                       protocol::Channel channel) {
  for (const auto& [id, membership] : members_) {
    if (membership.guild == guild) {
      Notify(id, news, channel);
    }
  }
}

void Server::Refuse(uint32_t id, const absl::Status& why) {
  if (absl::IsUnavailable(why) || absl::IsInternal(why) ||
      absl::IsAborted(why)) {
    std::cerr << "an action of player " << id << " failed: " << why << "\n";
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
    std::cout << WorldOf(kill.killer)->players().at(kill.killer).name
              << " killed "
              << WorldOf(kill.victim)->players().at(kill.victim).name
              << ", for faction " << kill.faction << std::endl;
  }
  for (const Capture& capture : copies_.TakeCaptures()) {
    metrics_.AddCapture(FactionName(copies_.content(), capture.to));
    std::cout << "faction " << capture.to << " took standard " << capture.point
              << " from faction " << capture.from << std::endl;
  }
  for (const Razing& razing : copies_.TakeRazings()) {
    metrics_.AddTowerTaken(FactionName(copies_.content(), razing.to));
    std::cout << "faction " << razing.to << " took a tower of faction "
              << razing.from << (razing.last ? ", its last" : "") << std::endl;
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
    std::cout << "nanommo server: "
              << absl::FormatDuration(
                     absl::FromChrono(now - timer_.expiry() - interval_))
              << " behind, so the ticks missed are let go" << std::endl;
  }
  timer_.expires_at(next);
  timer_.async_wait([this](std::error_code) { Tick(); });
}

void Server::ApplyInputs() {
  ZoneScoped;
  inputs_.Apply([this](uint32_t id) { return WorldOf(id); });
}

void Server::SaveChanged(const std::vector<WarKill>& kills) {
  ZoneScoped;
  const auto start = std::chrono::steady_clock::now();
  std::vector<uint32_t> everyone;
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      everyone.push_back(id);
    }
  }
  // Save writes nothing if a lease is lost. Drop those players and retry.
  for (absl::StatusOr<std::set<uint32_t>> lost =
           Save(everyone, std::nullopt, kills);
       lost.ok() && !lost->empty();
       lost = Save(everyone, std::nullopt, kills)) {
    for (const uint32_t id : *lost) {
      Drop(id, "lease", "their lease isn't this instance's any more");
    }
    std::erase_if(everyone,
                  [&lost](uint32_t id) { return lost->contains(id); });
  }
  metrics_.ObserveSave(std::chrono::steady_clock::now() - start);
}

void Server::RenewLeases() {
  ZoneScoped;
  const auto now = std::chrono::steady_clock::now();
  if (now - renewed_ < kRenewEvery) {
    return;
  }
  renewed_ = now;
  // One round trip for all leases, since it blocks the tick.
  const absl::StatusOr<std::set<uint32_t>> lost =
      players_.Renew(name_, leases_);
  if (!lost.ok()) {
    std::cerr << "couldn't renew " << leases_.size()
              << " leases: " << lost.status() << "\n";
    return;
  }
  // Another instance holds these leases and saves the players from here on.
  for (const uint32_t id : *lost) {
    std::cout << WorldOf(id)->players().at(id).name << "'s lease isn't "
              << leases_.at(id) << " any more" << std::endl;
    Drop(id, "lease", "their lease isn't this instance's any more");
  }
}

absl::StatusOr<std::set<uint32_t>> Server::Save(
    const std::vector<uint32_t>& ids, const std::optional<Traded>& traded,
    const std::vector<WarKill>& kills) {
  std::map<uint32_t, Progress> changed;
  std::map<uint32_t, protocol::Inventory> bags;
  std::map<uint32_t, std::string> leases;
  for (const uint32_t id : ids) {
    const auto lease = leases_.find(id);
    if (lease == leases_.end()) {
      continue;
    }
    const Player& player = WorldOf(id)->players().at(id);
    const Progress progress = ProgressOf(player, ReturnOf(id));
    if (progress != saved_[id]) {
      // Skip the bag unless its revision changed.
      if (progress.items_revision != saved_[id].items_revision) {
        bags[id] = player.inventory.items();
      }
      changed[id] = progress;
      leases[id] = lease->second;
    }
  }
  const absl::StatusOr<std::set<uint32_t>> lost =
      players_.Save(name_, changed, bags, leases, traded, kills);
  if (!lost.ok()) {
    std::cerr << "couldn't save " << changed.size()
              << " players: " << lost.status() << "\n";
    return lost.status();
  }
  for (const uint32_t id : *lost) {
    std::cout << "couldn't save " << WorldOf(id)->players().at(id).name
              << ", as their lease isn't " << leases.at(id) << " any more"
              << std::endl;
  }
  if (lost->empty()) {
    for (const auto& [id, progress] : changed) {
      saved_[id] = progress;
    }
    for (const auto& [id, bag] : bags) {
      copies_.BagSaved(id);
    }
  }
  return *lost;
}

void Server::Drop(uint32_t id, const char* kind, std::string_view why) {
  std::cout << "dropped " << WorldOf(id)->players().at(id).name
            << " without saving them, as " << why << TraceField() << std::endl;
  metrics_.AddDropped(kind);
  copies_.BagLost(id);
  // Erase the lease first, so that Leave skips the save.
  if (const auto lease = leases_.find(id); lease != leases_.end()) {
    players_.Release(name_, id, lease->second).IgnoreError();
    leases_.erase(lease);
  }
  sessions_.at(id)->Close();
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
    std::cerr << "couldn't record " << rows.size() << " events: " << added
              << "\n";
  }
}

void Server::ShowEvents(const std::vector<Event>& happened) {
  ZoneScoped;
  std::map<uint32_t, protocol::World> shown;
  for (const Event& event : happened) {
    const std::optional<protocol::Event> for_players = ForPlayers(event);
    const auto copy = copies_.all().find(event.copy);
    if (!for_players || copy == copies_.all().end()) {
      continue;
    }
    const protocol::Event& seen = *for_players;
    const Cell cell = CellOf(event.x, event.z);
    for (const auto& [id, player] : copy->second.world.players()) {
      if (sessions_.contains(id) && Near(CellOf(player.x, player.z), cell)) {
        *shown[id].add_events() = seen;
      }
    }
  }
  for (const auto& [id, events] : shown) {
    std::string frame = Frame(events);
    metrics_.AddBytesSent(frame.size());
    sessions_.at(id)->Send(std::move(frame));
  }
}

void Server::SendDrops() {
  ZoneScoped;
  const std::map<uint32_t, std::vector<DropChange>> changes =
      copies_.TakeDropChanges();
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      const auto session = sessions_.find(id);
      if (session == sessions_.end() || !take_drops_.contains(id)) {
        continue;
      }
      std::optional<protocol::Drops> news =
          DropNews(copy.world, copy_id, CellOf(player.x, player.z),
                   changes.at(copy_id), told_drops_[id]);
      if (!news) {
        continue;
      }
      protocol::World message;
      *message.mutable_drops() = *std::move(news);
      std::string frame = Frame(message);
      metrics_.AddBytesSent(frame.size());
      session->second->Send(std::move(frame));
    }
  }
}

void Server::Broadcast() {
  ZoneScoped;
  const auto start = std::chrono::steady_clock::now();
  // NPCs go out once per second, and when they turn or stop. Clients keep them
  // in between.
  const bool full = broadcasts_ == 0;
  broadcasts_ = (broadcasts_ + 1) % kFullEvery;
  protocol::Battle battle;
  const int64_t now = UnixMs() / 1000;
  if (const int64_t left = closes() - now; left > 0) {
    battle.set_left(static_cast<uint32_t>(left));
    if (const int64_t fights = this->fights(); fights != 0) {
      battle.set_lobby(
          static_cast<uint32_t>(std::max<int64_t>(fights - now, 0)));
    }
    const std::map<uint32_t, uint32_t> waiting = copies_.Waiting();
    battle.mutable_waiting()->insert(waiting.begin(), waiting.end());
    battle.mutable_kills()->insert(kills_.begin(), kills_.end());
    if (const Field* field = copies_.field(); field != nullptr) {
      battle.mutable_points()->insert(field->holders().begin(),
                                      field->holders().end());
      battle.mutable_score()->insert(field->score().begin(),
                                     field->score().end());
      const std::map<uint32_t, uint32_t> towers = field->Standing();
      battle.mutable_towers()->insert(towers.begin(), towers.end());
    }
  }
  std::chrono::nanoseconds delta{0};
  Tally tally;
  for (const auto& [id, copy] : copies_.all()) {
    delta += BroadcastCopy(id, copy, full, battle, tally);
  }
  metrics_.ObserveBroadcast(std::chrono::steady_clock::now() - start, delta);
  metrics_.AddPieces(tally.whole, tally.moved, tally.still, tally.held);
}

std::chrono::nanoseconds Server::BroadcastCopy(uint32_t copy_id,
                                               const Copy& copy, bool full,
                                               const protocol::Battle& battle,
                                               Tally& tally) {
  const World& land = copy.world;
  if (land.players().empty()) {
    return {};
  }
  ZoneScoped;
  // Serialized and hashed once per tick, shared by all clients.
  Units units;
  std::map<uint32_t, std::pair<protocol::Npc, std::string>> npcs;
  std::string blights;
  // Invisible game masters, filtered out for other players.
  absl::flat_hash_set<uint64_t> unseen;
  field_cells_.clear();
  units.reserve(land.players().size() + land.monsters().size());
  {
    ZoneScopedN("serialize");
    for (const auto& [id, player] : land.players()) {
      if (player.unseen) {
        unseen.insert(id);
      }
      const auto member = members_.find(id);
      units.emplace(
          id, Serialize(id, player,
                        member != members_.end() ? member->second.name : ""));
    }
    for (const auto& [id, monster] : land.monsters()) {
      units.emplace(kMonsterKeys + id, Serialize(id, monster));
    }
    // Field units are sent as monsters and share their id space.
    if (const Field* field = land.field(); field != nullptr) {
      const entt::registry& fighting = field->units();
      fighting.view<const Unit, const Monster, const Side>().each(
          [&](const Unit& unit, const Monster& boss, const Side& side) {
            units.emplace(kMonsterKeys + unit.id,
                          Serialize(unit.id, boss, side.faction));
            field_cells_[CellOf(boss.x, boss.z)].push_back(unit.id);
          });
      fighting.view<const Unit, const Tower, const Side>().each(
          [&](entt::entity entity, const Unit& unit, const Tower& tower,
              const Side& side) {
            protocol::Monster entry =
                ToProtocol(unit.id, tower, fighting.all_of<Razed>(entity));
            entry.set_faction(side.faction);
            units.emplace(
                kMonsterKeys + unit.id,
                Serialize(std::move(entry), {.x = tower.x, .z = tower.z}));
            field_cells_[CellOf(tower.x, tower.z)].push_back(unit.id);
          });
    }
    for (const auto& [id, npc] : land.npcs()) {
      if (full || npc.news) {
        const protocol::Npc entry = ToProtocol(id, npc);
        npcs.emplace(id, std::pair(entry, Unplaced(entry)));
      }
    }
    if (full) {
      protocol::World grounds;
      for (const Blighted& patch : land.blights().patches()) {
        *grounds.add_blights() = ToProtocol(patch);
      }
      blights = grounds.SerializeAsString();
    }
  }
  const int64_t sent = NowMicros();
  const protocol::Sky sky = SkyAt(copy.land, UnixMs(), skies_[copy.land]);
  std::chrono::nanoseconds delta{0};
  {
    ZoneScopedN("views");
    views_.Fill(land.players(), land.monsters(), copy.npc_cells, field_cells_);
  }
  for (const auto& [cell, view] : views_) {
    const std::vector<const Serialized*> in_view = UnitsIn(view, units);
    for (const uint32_t id : view.here) {
      ZoneScopedN("client");
      const auto session = sessions_.find(id);
      if (session == sessions_.end()) {
        continue;
      }
      std::vector<std::string> ground;
      const Player& player = land.players().at(id);
      // Position offsets within the view fit in 2-byte varints.
      const Position middle = MiddleOf(cell);
      const Origin origin{.x_cm = middle.x.centimetres(),
                          .z_cm = middle.z.centimetres()};
      const bool game_master = game_masters_.contains(player.name);
      // The view is shared by the cell, so copy it to remove hidden units.
      std::span<const Serialized* const> seen = in_view;
      std::vector<const Serialized*> hiding;
      if (!unseen.empty() && !game_master) {
        hiding = in_view;
        std::erase_if(hiding, [&](const Serialized* other) {
          return other->key() != id && unseen.contains(other->key());
        });
        seen = hiding;
      }
      const auto found = std::chrono::steady_clock::now();
      Chosen chosen = Delta(id, copy_id, seen, player, origin, sent, tally);
      std::vector<Piece>& pieces = chosen.pieces;
      delta += std::chrono::steady_clock::now() - found;
      if (!npcs.empty()) {
        for (const uint32_t npc : view.npcs) {
          if (const auto told = npcs.find(npc); told != npcs.end()) {
            const auto& [entry, bytes] = told->second;
            pieces.push_back(Placed(entry, bytes));
          }
        }
      }
      if (full) {
        if (!blights.empty()) {
          pieces.push_back({.bytes = blights});
        }
        // Piece holds views into ground, so fill it first. windows.h defines
        // near.
        const std::vector<protocol::GroundItem> lying =
            take_drops_.contains(id) ? std::vector<protocol::GroundItem>()
                                     : land.GroundNear(id);
        ground.reserve(lying.size() + 1);
        for (const protocol::GroundItem& item : lying) {
          ground.push_back(Unplaced(item));
        }
        if (!player.designs.empty()) {
          protocol::World designs;
          designs.mutable_designs()->insert(player.designs.begin(),
                                            player.designs.end());
          ground.push_back(designs.SerializeAsString());
        }
        for (std::size_t i = 0; i < lying.size(); ++i) {
          pieces.push_back(Placed(lying[i], ground[i]));
        }
        if (ground.size() > lying.size()) {
          pieces.push_back({.bytes = ground.back()});
        }
      }
      protocol::World you = YouIn(id, player, seed_ + Lands()[copy.land].seed,
                                  copy.land, inputs_.acked(id), middle);
      if (game_master) {
        you.mutable_game_master()->set_invisible(player.unseen);
        you.mutable_game_master()->set_invincible(player.invincible);
      }
      you.set_changes(chosen.changes);
      *you.mutable_sky() = sky;
      if (battle.left() > 0) {
        *you.mutable_battle() = battle;
      }
      std::string own = you.SerializeAsString();
      // The own part is repeated in each datagram and counted each time.
      std::size_t world = 0;
      const auto udp = udp_clients_.find(id);
      if (udp != udp_clients_.end()) {
        std::vector<std::string> parts;
        {
          ZoneScopedN("split");
          parts = Split(pieces, origin, sent, own.size());
        }
        ZoneScopedN("send");
        // Datagrams keep message boundaries, so there is no length prefix.
        for (std::string& part : parts) {
          const auto bytes =
              std::make_shared<const std::string>(std::move(part));
          world += bytes->size() + own.size();
          SendTo(udp->second, bytes, own);
        }
      } else {
        ZoneScopedN("send");
        protocol::World stamp;
        stamp.set_sent(sent);
        std::string bytes = stamp.SerializeAsString();
        for (const Piece& piece : pieces) {
          AppendTo(bytes, piece, origin);
        }
        const auto whole =
            std::make_shared<const std::string>(std::move(bytes));
        world = kHeaderSize + whole->size() + own.size();
        session->second->Send(whole, std::move(own));
      }
      metrics_.AddBytesSent(world);
      metrics_.ObserveWorld(world);
    }
  }
  return delta;
}

Chosen Server::Delta(uint32_t id, uint32_t copy_id,
                     std::span<const Serialized* const> units,
                     const Player& player, Origin origin, int64_t sent,
                     Tally& tally) {
  ZoneScoped;
  Remembered& remembered = remembered_[id];
  remembered.Start(sent, copy_id);
  return Choose(remembered, units, id, player, origin, kBudget,
                take_changes_.contains(id), tally);
}

void Server::SendChat() {
  ZoneScoped;
  if (chat_.chat().empty()) {
    return;
  }
  const auto bytes =
      std::make_shared<const std::string>(chat_.SerializeAsString());
  for (const auto& [id, session] : sessions_) {
    metrics_.AddBytesSent(kHeaderSize + bytes->size());
    session->Send(bytes, {});
  }
  chat_.Clear();
}

void Server::SendBags() {
  ZoneScoped;
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      const uint32_t revision = player.inventory.revision();
      const auto session = sessions_.find(id);
      // Over TCP, since a bag is sent once per change.
      if (session == sessions_.end() || sent_bags_[id] == revision) {
        continue;
      }
      std::string frame = Frame(BagOf(player));
      metrics_.AddBytesSent(frame.size());
      session->second->Send(std::move(frame));
      sent_bags_[id] = revision;
    }
  }
}

void Server::SendQuests() {
  ZoneScoped;
  for (const auto& [copy_id, copy] : copies_.all()) {
    for (const auto& [id, player] : copy.world.players()) {
      const auto session = sessions_.find(id);
      const auto sent = sent_quests_.find(id);
      // Revisions restart at 0 on login, so an empty quest list is sent too.
      if (session == sessions_.end() ||
          (sent != sent_quests_.end() &&
           sent->second == player.quests_revision)) {
        continue;
      }
      std::string frame = Frame(QuestsOf(player));
      metrics_.AddBytesSent(frame.size());
      session->second->Send(std::move(frame));
      sent_quests_[id] = player.quests_revision;
    }
  }
}

void Server::SendGuilds() {
  ZoneScoped;
  // Reads each guild's roster at most once per call.
  std::map<uint32_t, std::vector<protocol::GuildMember>> rosters;
  for (const uint32_t id : guild_news_) {
    const auto session = sessions_.find(id);
    if (session == sessions_.end()) {
      continue;
    }
    // An empty Guild tells the client that the player has none.
    protocol::World news;
    protocol::Guild* guild = news.mutable_guild();
    if (const auto member = members_.find(id); member != members_.end()) {
      guild->set_name(member->second.name);
      guild->set_rank(member->second.rank);
      auto roster = rosters.find(member->second.guild);
      if (roster == rosters.end()) {
        roster =
            rosters.emplace(member->second.guild, Roster(member->second.guild))
                .first;
      }
      guild->mutable_members()->Add(roster->second.begin(),
                                    roster->second.end());
      if (const War* war = WarOf(member->second.guild); war != nullptr) {
        const bool challenger = war->challenger == member->second.guild;
        protocol::GuildWar* shown = guild->mutable_war();
        shown->set_enemy(challenger ? war->challenged_name
                                    : war->challenger_name);
        shown->set_kills(challenger ? war->challenger_kills
                                    : war->challenged_kills);
        shown->set_enemy_kills(challenger ? war->challenged_kills
                                          : war->challenger_kills);
        shown->set_left(static_cast<uint32_t>(war->left.count()));
      }
    }
    std::string frame = Frame(news);
    metrics_.AddBytesSent(frame.size());
    session->second->Send(std::move(frame));
  }
  guild_news_.clear();
}

void Server::SendTrades() {
  ZoneScoped;
  // An empty Trade ends the trade on the client.
  for (const uint32_t id : copies_.TakeTradeNews()) {
    const auto session = sessions_.find(id);
    const World* land = WorldOf(id);
    if (session == sessions_.end() || land == nullptr) {
      continue;
    }
    protocol::World news;
    *news.mutable_trade() = land->TradeOf(id);
    std::string frame = Frame(news);
    metrics_.AddBytesSent(frame.size());
    session->second->Send(std::move(frame));
  }
}

void Server::SendDuels() {
  ZoneScoped;
  // An empty Duel ends the duel on the client.
  for (const uint32_t id : copies_.TakeDuelNews()) {
    const auto session = sessions_.find(id);
    const World* land = WorldOf(id);
    if (session == sessions_.end() || land == nullptr) {
      continue;
    }
    protocol::World news;
    *news.mutable_duel() = land->DuelOf(id);
    std::string frame = Frame(news);
    metrics_.AddBytesSent(frame.size());
    session->second->Send(std::move(frame));
  }
}

void Server::ActInParty(uint32_t id, const protocol::PartyAction& action) {
  if (!limits_.at(id).duel.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  switch (action.action_case()) {
    case protocol::PartyAction::kInvite:
      InviteToParty(id, action.invite());
      break;
    case protocol::PartyAction::kAccept: {
      const absl::StatusOr<uint32_t> party =
          parties_.Accept(id, std::chrono::steady_clock::now());
      if (!party.ok()) {
        Refuse(id, party.status());
        party_news_.insert(id);
        break;
      }
      const Sentence joined =
          Msg("$0 joined the party.", Name(WorldOf(id)->players().at(id).name));
      for (const uint32_t member : parties_.all().at(*party).members) {
        Notify(member, joined);
      }
      break;
    }
    case protocol::PartyAction::kDecline:
      if (const uint32_t from = parties_.Decline(id);
          from != 0 && sessions_.contains(from)) {
        Notify(from, Msg("$0 said no to your party.",
                         Name(WorldOf(id)->players().at(id).name)));
      }
      party_news_.insert(id);
      break;
    case protocol::PartyAction::kLeave:
      if (parties_.Of(id) == 0) {
        Refuse(id, Msg("You're in no party."));
        break;
      }
      LeaveParty(id);
      Notify(id, Msg("You left the party."));
      break;
    case protocol::PartyAction::ACTION_NOT_SET:
      break;
  }
}

void Server::InviteToParty(uint32_t id, const std::string& name) {
  const uint32_t asked = PlayerNamed(name);
  if (asked == 0) {
    Refuse(id, Msg("Nobody of that name is playing in $0 now.", Name(name_)));
    return;
  }
  const std::string& asked_name = WorldOf(asked)->players().at(asked).name;
  if (asked != id && parties_.Of(asked) != 0) {
    Refuse(id, Msg("$0 is in a party already.", Name(asked_name)));
    return;
  }
  if (const absl::Status invited =
          parties_.Invite(id, asked, std::chrono::steady_clock::now());
      !invited.ok()) {
    Refuse(id, invited);
    return;
  }
  party_news_.insert(asked);
  Notify(id, Msg("You asked $0 to join your party.", Name(asked_name)));
}

void Server::JoinLiveParty(uint32_t id, const std::string& name) {
  const bool leads = absl::EqualsIgnoreCase(name, live_party_);
  if (live_party_.empty() || (game_masters_.contains(name) && !leads)) {
    return;
  }
  if (!parties_.all().contains(live_party_id_)) {
    live_party_id_ = parties_.Start(id);
    parties_.Keep(live_party_id_);
  } else {
    parties_.Join(live_party_id_, id, leads);
  }
}

void Server::LeaveParty(uint32_t id) {
  const uint32_t party = parties_.Of(id);
  if (party == 0) {
    return;
  }
  const std::vector<uint32_t> members = parties_.all().at(party).members;
  parties_.Leave(id);
  const Sentence left =
      Msg("$0 left the party.", Name(WorldOf(id)->players().at(id).name));
  for (const uint32_t member : members) {
    party_news_.insert(member);
    if (member != id && party != live_party_id_) {
      Notify(member, left);
    }
  }
}

void Server::SendParties() {
  ZoneScoped;
  for (const uint32_t id : parties_.Expire(std::chrono::steady_clock::now())) {
    party_news_.insert(id);
  }
  if (party_news_.empty() && ++party_ticks_ % kPartyEvery != 0) {
    return;
  }
  for (const auto& [party_id, party] : parties_.all()) {
    protocol::World news;
    for (const uint32_t member : party.members) {
      const Player& player = WorldOf(member)->players().at(member);
      protocol::PartyMember* shown = news.mutable_party()->add_members();
      shown->set_id(member);
      shown->set_name(player.name);
      shown->set_level(
          static_cast<uint32_t>(LevelFor(player.experience).number));
      shown->set_health(static_cast<uint32_t>(std::max(player.health, 0)));
      shown->set_max_health(static_cast<uint32_t>(MaxHealthOf(player)));
    }
    const auto bytes =
        std::make_shared<const std::string>(news.SerializeAsString());
    std::string& sent = sent_parties_[party_id];
    const bool changed = *bytes != sent;
    for (const uint32_t member : party.members) {
      if (changed || party_news_.contains(member)) {
        metrics_.AddBytesSent(kHeaderSize + bytes->size());
        sessions_.at(member)->Send(bytes, {});
      }
      party_news_.erase(member);
    }
    sent = *bytes;
  }
  std::erase_if(sent_parties_, [this](const auto& sent) {
    return !parties_.all().contains(sent.first);
  });
  // Players without a party, who may have a pending invitation.
  for (const uint32_t id : party_news_) {
    const auto session = sessions_.find(id);
    if (session == sessions_.end()) {
      continue;
    }
    protocol::World news;
    protocol::Party* party = news.mutable_party();
    if (const uint32_t from = parties_.InvitedBy(id); from != 0) {
      party->set_invited_by(WorldOf(from)->players().at(from).name);
    }
    std::string frame = Frame(news);
    metrics_.AddBytesSent(frame.size());
    session->second->Send(std::move(frame));
  }
  party_news_.clear();
}

std::vector<protocol::GuildMember> Server::Roster(uint32_t guild) {
  absl::StatusOr<std::vector<protocol::GuildMember>> roster =
      guilds_.Roster(guild);
  if (!roster.ok()) {
    std::cerr << "couldn't read guild " << guild
              << "'s roster: " << roster.status() << "\n";
    return {};
  }
  for (protocol::GuildMember& member : *roster) {
    if (World* land = WorldOf(member.id()); land != nullptr) {
      member.set_online(true);
      member.set_level(static_cast<uint32_t>(
          LevelFor(land->players().at(member.id()).experience).number));
    }
  }
  return *std::move(roster);
}

void Server::SendTo(const asio::ip::udp::endpoint& client,
                    std::shared_ptr<const std::string> part, std::string own) {
  auto tail = std::make_shared<const std::string>(std::move(own));
  const std::array buffers{asio::buffer(*part), asio::buffer(*tail)};
  // The handler owns the buffers until the send completes.
  udp_.async_send_to(buffers, client,
                     [part = std::move(part), tail = std::move(tail)](
                         std::error_code, std::size_t) {});
}

}  // namespace nanommo
