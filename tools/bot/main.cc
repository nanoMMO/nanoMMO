#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>  // NOLINT(build/c++17)
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_split.h"
#include "asio/io_context.hpp"
#include "asio/ip/tcp.hpp"
#include "asio/signal_set.hpp"
#include "asio/ssl/context.hpp"
#include "asio/steady_timer.hpp"
#include "prometheus/exposer.h"

#include "common/content/content.h"
#include "common/protocol/clock.h"
#include "common/protocol/login_client.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/places.h"
#include "common/protocol/settings.h"
#include "common/protocol/tls.h"
#include "common/protocol/version.h"
#include "common/terrain/terrain.h"
#include "tools/bot/attendance.h"
#include "tools/bot/backoff.h"
#include "tools/bot/bot.h"
#include "tools/bot/bot_metrics.h"
#include "tools/bot/escort.h"
#include "tools/bot/factions.h"
#include "tools/bot/town_commands.h"

namespace {

constexpr uint16_t kGamePort = 7777;
constexpr uint16_t kLoginPort = 7778;
constexpr uint16_t kMetricsPort = 9465;

// Doesn't divide the 50 ms tick, so the frames spread over it.
constexpr std::chrono::milliseconds kFrame(16);

// World on kGamePort.
constexpr char kWorld[] = "Ember";

// Meters.
constexpr float kCamp = 8.0f;
constexpr float kSpacing = 1.5f;

// Time for a bot to connect, or to notice a lost connection.
constexpr std::chrono::seconds kGrace(5);

// LogIn blocks the thread of all bots.
constexpr int kRejoinsPerSecond = 5;

// Default delay between logins in a town, and seconds between reads of the
// town's file.
constexpr std::chrono::milliseconds kTownGap(2000);
constexpr int kTownRead = 10;

constexpr auto kHuntFor = std::chrono::minutes(2);
// Time beside the followed player before a bot takes turns.
constexpr auto kStayFor = std::chrono::minutes(4);
constexpr auto kChallengeFor = std::chrono::seconds(60);

constexpr auto kLostFor = std::chrono::seconds(5);
constexpr auto kSummonEvery = std::chrono::seconds(20);
// Without a bot that sees the followed player, as after a logout.
constexpr auto kAwayAfter = std::chrono::minutes(1);
// Bots brought to the heralds per second.
constexpr int kMusters = 3;
// In meters.
constexpr float kBesideHerald = 2.5f;
// Where the keeper stays, in centimeters.
constexpr int32_t kKeeperX = -7850;
constexpr int32_t kKeeperZ = -7350;

// Handlers of a bot that left still refer to it for a moment.
constexpr auto kForgetAfter = std::chrono::minutes(1);

// For the world to save the keeper's bag, before which nobody else can take
// what the keeper dropped.
constexpr auto kSaddleFor = std::chrono::seconds(60);
constexpr int kSaddleTries = 2;

constexpr auto kFoundAgain = std::chrono::seconds(30);
// Invitations expire after a minute.
constexpr auto kAskAgain = std::chrono::seconds(61);
constexpr int kLeaveAtOnce = 5;
// Guilds::kMostMembers of the server.
constexpr int kMostMembers = 100;

// m/s from the west.
constexpr std::pair<std::string_view, float> kWinds[] = {
    {"calm", 0.0f}, {"breeze", 6.0f}, {"gale", 22.0f}};

// Viewers choose the key, so no text of theirs reaches the chat.
constexpr std::pair<std::string_view, std::string_view> kSayings[] = {
    {"hi", "Hi all!"}, {"gg", "GG!"},         {"wow", "Wow!"},
    {"lol", "Haha"},   {"hype", "Let's go!"}, {"bye", "Bye all!"},
};

absl::StatusOr<nanommo::protocol::LoginReply> Ask(
    const std::string& host, asio::ssl::context& tls,
    const nanommo::protocol::LoginRequest& request) {
  absl::StatusOr<nanommo::protocol::LoginReply> reply =
      nanommo::LogIn(host, kLoginPort, tls, request);
  if (reply.ok() && !reply->ok()) {
    return absl::PermissionDeniedError(reply->error());
  }
  return reply;
}

// FNV-1a.
uint32_t Hash(std::string_view text) {
  uint32_t hash = 2166136261u;
  for (const char c : text) {
    hash = (hash ^ static_cast<uint8_t>(c)) * 16777619u;
  }
  return hash;
}

struct TownGuild {
  std::string name;
  std::chrono::steady_clock::time_point founded;
};

// Share of the bots that follow at a time, [0, 1].
float FollowShare() {
  float share = 0.0f;
  return absl::SimpleAtof(nanommo::Setting("NANOMMO_TOWN_FOLLOW_SHARE", "0.6"),
                          &share)
             ? std::clamp(share, 0.0f, 1.0f)
             : 0.6f;
}

// The most bots that follow at a time, however many there are. 0 for no limit.
int MostFollowers() {
  int most = 0;
  return absl::SimpleAtoi(nanommo::Setting("NANOMMO_TOWN_FOLLOWERS", "0"),
                          &most)
             ? std::max(most, 0)
             : 0;
}

// Bots that fly beside the followed player at a time.
uint32_t MostFlyers() {
  uint32_t most = 0;
  return absl::SimpleAtoi(nanommo::Setting("NANOMMO_TOWN_FLYERS", "6"), &most)
             ? std::min(most, nanommo::kMostFlyers)
             : 6;
}

// 0 if no mount has wings.
uint32_t WingedMount(const nanommo::Content& content) {
  const auto found = std::ranges::find_if(
      content.items.by_id,
      [](const auto& item) { return item.second.mount().has_wings(); });
  return found != content.items.by_id.end() ? found->first : 0;
}

// Comma-separated.
std::vector<TownGuild> TownGuilds(const std::string& names) {
  std::vector<TownGuild> guilds;
  for (const std::string_view name :
       absl::StrSplit(names, ',', absl::SkipWhitespace())) {
    guilds.push_back({.name = std::string(absl::StripAsciiWhitespace(name))});
  }
  return guilds;
}

struct Who {
  std::string account;
  std::string name;
  std::optional<nanommo::protocol::Looks> looks;
};

// Creates the account and the character on first use. Returns a token.
absl::StatusOr<std::string> LogIn(const std::string& host,
                                  asio::ssl::context& tls, const Who& who) {
  nanommo::protocol::LoginRequest request;
  request.set_username(who.account);
  request.set_password(
      nanommo::Setting("NANOMMO_BOT_PASSWORD", "bot-password"));
  request.set_version(nanommo::kVersion);
  absl::StatusOr<nanommo::protocol::LoginReply> reply = Ask(host, tls, request);
  if (absl::IsPermissionDenied(reply.status())) {
    request.set_new_account(true);
    reply = Ask(host, tls, request);
  }
  if (!reply.ok()) {
    return reply.status();
  }
  nanommo::protocol::LoginRequest next;
  next.set_session(reply->session());
  const auto mine = [](const nanommo::protocol::LoginReply& listed) {
    const auto found = std::ranges::find_if(
        listed.characters(),
        [](const nanommo::protocol::CharacterListing& character) {
          return character.world() == kWorld;
        });
    return found != listed.characters().end() ? found->id() : 0u;
  };
  uint32_t character = mine(*reply);
  if (character == 0) {
    nanommo::protocol::LoginRequest create = next;
    create.set_create_character(true);
    create.set_world(kWorld);
    create.set_name(who.name);
    if (who.looks) {
      *create.mutable_looks() = *who.looks;
    }
    reply = Ask(host, tls, create);
    // The name may be taken by another account.
    if (!reply.ok() && absl::IsPermissionDenied(reply.status())) {
      create.set_name(who.name.substr(0, 13) + "_" +
                      std::to_string(10 + Hash(who.name) % 90));
      reply = Ask(host, tls, create);
    }
    if (!reply.ok()) {
      return reply.status();
    }
    character = mine(*reply);
  }
  next.set_enter(true);
  next.set_character(character);
  reply = Ask(host, tls, next);
  if (!reply.ok()) {
    return reply.status();
  }
  return reply->token();
}

// One name per line, 3 to 16 letters, digits and underscores.
std::vector<std::string> ReadNames(const std::string& file) {
  std::vector<std::string> names;
  std::ifstream in(file);
  std::string line;
  while (std::getline(in, line)) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
      line.pop_back();
    }
    const bool fits = line.size() >= 3 && line.size() <= 16 &&
                      std::ranges::all_of(line, [](char c) {
                        return (c >= 'a' && c <= 'z') ||
                               (c >= 'A' && c <= 'Z') ||
                               (c >= '0' && c <= '9') || c == '_';
                      });
    if (fits && std::ranges::find(names, line) == names.end()) {
      names.push_back(line);
    }
  }
  return names;
}

const char* Outcome(const absl::Status& status) {
  if (status.ok()) {
    return "ok";
  }
  if (absl::IsPermissionDenied(status)) {
    return "refused";
  }
  return absl::IsDeadlineExceeded(status) ? "timeout" : "failed";
}

class Swarm {
 public:
  Swarm(asio::io_context& io, asio::ssl::context& tls, std::string login,
        std::string host, asio::ip::tcp::resolver::results_type server,
        int count, std::chrono::milliseconds ramp, int first, bool udp,
        bool war, bool campus, std::string town, nanommo::BotMetrics& metrics,
        const nanommo::Content& content)
      : io_(io),
        tls_(tls),
        login_(std::move(login)),
        host_(std::move(host)),
        server_(std::move(server)),
        count_(count),
        first_(first),
        udp_(udp),
        war_(war),
        campus_(campus),
        town_(std::move(town)),
        gap_(count > 0 ? ramp / count : ramp),
        metrics_(metrics),
        content_(content),
        timer_(io),
        report_(io),
        frame_(io),
        random_(static_cast<uint32_t>(first)),
        mount_(WingedMount(content)) {
    if (!town_.empty()) {
      // The keeper is first, and has to be in NANOMMO_GAME_MASTERS.
      if (!keeper_.empty()) {
        named_.push_back(keeper_);
      }
      ReadFiles();
      // Skip old commands.
      commands_ = (std::filesystem::path(town_).parent_path() / "commands.txt")
                      .string();
      std::error_code ignored;
      read_to_ = std::filesystem::file_size(commands_, ignored);
      if (ignored) {
        read_to_ = 0;
      }
      count_ = static_cast<int>(named_.size());
      at_start_ = count_;
      gap_ = ramp.count() > 0 && count_ > 0 ? ramp / count_ : kTownGap;
    }
    Add();
    Report();
    frame_.expires_after(kFrame);
    frame_.async_wait([this](std::error_code) { Look(); });
  }

 private:
  // Odd numbers join Red, even ones Blue. The first of each leads.
  std::optional<nanommo::Side> SideOf(int number) const {
    if (!war_) {
      return std::nullopt;
    }
    const bool red = number % 2 == 1;
    nanommo::Side side{.guild = red ? "Red" : "Blue",
                       .enemy = red ? "Blue" : "Red"};
    // Rows of five at the camp.
    const int place = (number - first_) / 2;
    const int line = place / 5;
    const int in_line = place % 5;
    side.size = (count_ + (place * 2 == number - first_ ? 1 : 0)) / 2;
    side.camp_x =
        (red ? -1.0f : 1.0f) * (kCamp + static_cast<float>(line) * kSpacing);
    side.camp_z = (static_cast<float>(in_line) - 2.0f) * kSpacing;
    if (number - first_ < 2) {
      side.leads = true;
      for (int other = number + 2; other < first_ + count_; other += 2) {
        side.recruits.push_back("bot" + std::to_string(other));
      }
    }
    return side;
  }

  Who WhoIs(int number) const {
    if (town_.empty()) {
      const std::string name = "bot" + std::to_string(number);
      return {.account = name, .name = name};
    }
    const std::string& name = named_[static_cast<std::size_t>(number - first_)];
    const uint32_t hash = Hash(name);
    char account[16];
    std::snprintf(account, sizeof(account), "v%08x", hash);
    nanommo::protocol::Looks looks;
    looks.set_build(hash % 4u);
    looks.set_skin((hash >> 2u) % 10u);
    looks.set_hair_color((hash >> 6u) % 8u);
    looks.set_hair((hash >> 9u) % 8u);
    looks.set_eyes((hash >> 12u) % 3u);
    looks.set_eye_lines((hash >> 16u) % 2u);
    looks.set_mouth((hash >> 18u) % 4u);
    return {.account = account, .name = name, .looks = looks};
  }

  std::unique_ptr<nanommo::Bot> MakeBot(int number) {
    auto bot =
        std::make_unique<nanommo::Bot>(io_, tls_, static_cast<uint32_t>(number),
                                       udp_, content_, SideOf(number), campus_);
    bot->set_stroll(!town_.empty());
    bot->set_still(!keeper_.empty() && number == first_);
    if (!town_.empty() && (keeper_.empty() || number != first_)) {
      const auto place = static_cast<std::size_t>(number - first_);
      bot->set_joins(guilds_.empty() ? "" : guilds_[GuildOf(place)].name);
    }
    if (!town_.empty() && !streamer_.empty() &&
        (keeper_.empty() || number != first_)) {
      const auto now = std::chrono::steady_clock::now();
      bot->Follow(streamer_, std::chrono::steady_clock::time_point::max());
      // Who comes later sees the followed player first.
      bot->Roam(share_, number < first_ + at_start_ ? now : now + kStayFor);
    }
    return bot;
  }

  // Returns the names that are new.
  std::vector<std::string> ReadFiles() {
    std::vector<std::string> names = ReadNames(town_);
    std::ranges::copy(ReadNames(nanommo::Setting("NANOMMO_TOWN_CROWD", "")),
                      std::back_inserter(names));
    std::erase(names, keeper_);
    attendance_.Read(names);
    std::vector<std::string> added;
    for (const std::string& name : names) {
      if (std::ranges::find(named_, name) == named_.end()) {
        named_.push_back(name);
        added.push_back(name);
      }
    }
    share_ = nanommo::FollowShareOf(follow_share_, most_followers_,
                                    attendance_.count());
    return added;
  }

  bool Out(std::size_t place) const {
    return !town_.empty() && named_[place] != keeper_ &&
           !attendance_.In(named_[place]);
  }

  void ReadTown() {
    if (town_.empty()) {
      return;
    }
    for (const std::string& name : ReadFiles()) {
      std::cout << "nanommo bot: " << name << " comes to town" << std::endl;
    }
    for (std::size_t i = 0; i < bots_.size(); ++i) {
      bots_[i]->set_share(share_);
      if (Out(i) && bots_[i]->connected()) {
        bots_[i]->Leave();
        // Logs in again as soon as the name is back.
        retries_[i] = {.next = std::chrono::steady_clock::now()};
        std::cout << "nanommo bot: " << named_[i] << " leaves town"
                  << std::endl;
      }
    }
    count_ = static_cast<int>(named_.size());
    if (!adding_) {
      Add();
    }
  }

  // Lines of "<name> <command> [<word>]", appended by the chat watcher.
  void ReadCommands() {
    if (town_.empty()) {
      return;
    }
    // Hide the keeper after each login.
    if (!keeper_.empty() && !bots_.empty() && bots_[0]->connected() &&
        hidden_ != bots_[0].get()) {
      nanommo::protocol::Input hide;
      hide.set_vanish(true);
      bots_[0]->Act(hide);
      hidden_ = bots_[0].get();
    }
    // Logged for the chat watcher.
    if (!keeper_.empty() && !bots_.empty() && bots_[0]->connected()) {
      const nanommo::protocol::Weather weather = bots_[0]->sky().weather();
      if (weather != weather_) {
        weather_ = weather;
        std::cout << "nanommo bot: the weather is "
                  << absl::AsciiStrToLower(
                         nanommo::protocol::Weather_Name(weather).substr(8))
                  << std::endl;
      }
    }
    ReadLines();
    using Command = nanommo::TownCommands::Command;
    pending_.Drain(
        std::chrono::steady_clock::now(),
        [this](const Command& next) {
          const auto* actor = Named(next.global() ? keeper_ : next.who);
          // connected() is true before the first snapshot and the skills
          // arrive.
          return actor != nullptr && actor->connected() &&
                 !actor->name().empty() &&
                 (next.action != "skill" || !actor->skills().empty());
        },
        [this](const Command& next) { Obey(next); },
        [](const Command& next) {
          std::cerr << "nanommo bot: timed out waiting for " << next.who << " "
                    << next.action << "\n";
        });
  }

  void ReadLines() {
    std::ifstream in(commands_);
    if (!in) {
      return;
    }
    in.seekg(0, std::ios::end);
    const auto size = static_cast<std::uintmax_t>(in.tellg());
    if (size < read_to_) {
      read_to_ = 0;  // The file was truncated.
    }
    in.seekg(static_cast<std::streamoff>(read_to_));
    std::string line;
    while (std::getline(in, line)) {
      if (in.eof()) {
        break;  // Incomplete line, read again next time.
      }
      read_to_ += line.size() + 1;
      pending_.Add(line, std::chrono::steady_clock::now());
    }
  }

  nanommo::Bot* Named(std::string_view name) {
    const auto found = std::ranges::find(named_, name);
    const auto index = static_cast<std::size_t>(found - named_.begin());
    return found != named_.end() && index < bots_.size() ? bots_[index].get()
                                                         : nullptr;
  }

  void Obey(const nanommo::TownCommands::Command& next) {
    const std::string& who = next.who;
    const std::string& command = next.action;
    std::string word = next.word;
    nanommo::Bot* keeper = keeper_.empty() ? nullptr : Named(keeper_);
    nanommo::Bot* bot = who != keeper_ ? Named(who) : nullptr;
    const auto now = std::chrono::steady_clock::now();
    nanommo::protocol::Input input;
    // SetWeather and SetTime change the sender's land alone.
    if (next.global() && keeper && !streamer_.empty()) {
      nanommo::protocol::Input join;
      join.mutable_summon()->set_name(keeper_);
      join.mutable_summon()->set_to(streamer_);
      keeper->Act(join);
    }
    if (command == "weather" && keeper) {
      nanommo::protocol::SetWeather& set = *input.mutable_weather();
      nanommo::protocol::Weather weather = nanommo::protocol::WEATHER_CLEAR;
      if (word != "auto") {
        if (!nanommo::protocol::Weather_Parse(
                "WEATHER_" + absl::AsciiStrToUpper(word), &weather)) {
          return;
        }
        set.set_weather(weather);
        set.set_strength(1.0f);
      }
      keeper->Act(input);
    } else if (command == "time" && keeper) {
      nanommo::protocol::SetTime& set = *input.mutable_time();
      if (word == "sunrise" || word == "dawn") {
        set.set_day(0.25f);
      } else if (word == "noon" || word == "day") {
        set.set_day(0.5f);
      } else if (word == "sunset" || word == "dusk") {
        set.set_day(0.75f);
      } else if (word == "midnight" || word == "night") {
        set.set_day(0.0f);
      } else if (word != "auto") {
        return;
      }
      keeper->Act(input);
    } else if (command == "war" && bot && guilds_.size() == 2) {
      const bool first = bot->guild().name() == guilds_[0].name;
      input.mutable_guild()->set_war(guilds_[first ? 1 : 0].name);
      bot->Act(input);
    } else if (command == "wind" && keeper) {
      const auto wind =
          std::ranges::find(kWinds, std::string_view(word),
                            &std::pair<std::string_view, float>::first);
      if (wind == std::end(kWinds)) {
        return;
      }
      input.mutable_weather()->mutable_wind()->set_x(wind->second);
      keeper->Act(input);
    } else if (command == "battle" && keeper && who == keeper_) {
      uint32_t lobby = 0;
      uint32_t minutes = 0;
      const std::size_t comma = word.find(',');
      if (comma == std::string::npos ||
          !absl::SimpleAtoi(word.substr(0, comma), &lobby) ||
          !absl::SimpleAtoi(word.substr(comma + 1), &minutes)) {
        return;
      }
      input.set_battle(minutes);
      input.set_lobby(lobby);
      keeper->Act(input);
    } else if (command == "restart" && keeper && who == keeper_ &&
               !streamer_.empty()) {
      input.set_start_over(streamer_);
      keeper->Act(input);
    } else if (command == "bring" && keeper && who == keeper_ &&
               !streamer_.empty()) {
      float x = 0.0f;
      float z = 0.0f;
      const std::size_t comma = word.find(',');
      if (comma == std::string::npos ||
          !absl::SimpleAtof(word.substr(0, comma), &x) ||
          !absl::SimpleAtof(word.substr(comma + 1), &z)) {
        return;
      }
      nanommo::protocol::Input come;
      come.mutable_summon()->set_name(keeper_);
      come.mutable_summon()->set_to(streamer_);
      keeper->Act(come);
      nanommo::protocol::Input back;
      back.mutable_teleport()->set_x_cm(kKeeperX);
      back.mutable_teleport()->set_z_cm(kKeeperZ);
      input.mutable_teleport()->set_x_cm(static_cast<int32_t>(x * 100.0f));
      input.mutable_teleport()->set_z_cm(static_cast<int32_t>(z * 100.0f));
      input.mutable_summon()->set_name(streamer_);
      keeper->Act(input);
      keeper->Act(back);
    } else if (command == "follow" && bot && !streamer_.empty()) {
      bot->Follow(streamer_, std::chrono::steady_clock::time_point::max());
      bot->Roam(share_, now + kStayFor);
    } else if (command == "pet" && (bot || (keeper && who == keeper_))) {
      if (bot) {
        bot->PetSoon();
      } else {
        for (const auto& each : bots_) {
          each->PetSoon();
        }
      }
    } else if (command == "stroll" && bot) {
      bot->Follow("", now);
      bot->Hunt(now);
    } else if (command == "hunt" && bot) {
      bot->Hunt(now + kHuntFor);
    } else if (command == "duel" && bot) {
      std::vector<std::string> others;
      for (std::size_t i = keeper_.empty() ? 0 : 1; i < bots_.size(); ++i) {
        if (named_[i] != who && bots_[i]->connected()) {
          others.push_back(named_[i]);
        }
      }
      if (others.empty()) {
        return;
      }
      word = others[std::uniform_int_distribution<std::size_t>(
          0, others.size() - 1)(random_)];
      bot->Challenge(word, now + kChallengeFor);
    } else if (command == "say" && bot) {
      const auto saying = std::ranges::find(
          kSayings, std::string_view(word),
          &std::pair<std::string_view, std::string_view>::first);
      if (saying == std::end(kSayings)) {
        return;
      }
      input.set_say(std::string(saying->second));
      bot->Act(input);
    } else if (command == "skill" && bot && !bot->skills().empty()) {
      input.set_skill(bot->skills()[std::uniform_int_distribution<std::size_t>(
          0, bot->skills().size() - 1)(random_)]);
      bot->Act(input);
    } else {
      return;
    }
    std::cout << "nanommo bot: " << who << " " << command
              << (word.empty() ? "" : " " + word) << std::endl;
  }

  void Gather() {
    if (town_.empty() || keeper_.empty() || streamer_.empty() ||
        bots_.empty() || !bots_[0]->connected()) {
      return;
    }
    const auto now = std::chrono::steady_clock::now();
    std::optional<int> seen_in;
    std::size_t delvers = 0;
    for (std::size_t i = 0; i < bots_.size(); ++i) {
      nanommo::Bot& bot = *bots_[i];
      if (bot.connected() && bot.Sees(streamer_)) {
        seen_in = static_cast<int>(bot.land());
        seen_ = now;
      }
      // The viewers' characters come first in the list.
      bot.set_delves(i > 0 && bot.connected() && !bot.marches() &&
                     delvers < nanommo::kMostDelvers);
      delvers += bot.delves() ? 1 : 0;
    }
    const bool away = now - seen_ >= kAwayAfter;
    for (std::size_t i = 1; i < bots_.size(); ++i) {
      nanommo::Bot& bot = *bots_[i];
      if (!bot.connected() || bot.name().empty()) {
        continue;
      }
      bool summon = !bot.marches() && bot.lost() >= kLostFor &&
                    now - summoned_[bot.name()] >= kSummonEvery;
      std::string to = streamer_;
      // One at a time looks for the player, and the rest go home.
      if (summon && away) {
        if (now - looked_ >= kSummonEvery) {
          looked_ = now;
        } else {
          to = bot.land() != 0 ? InTown() : "";
          summon = !to.empty();
        }
      } else if (summon) {
        switch (nanommo::RejoinsAt(bot.delves(), seen_in)) {
          case nanommo::Rejoins::kPlayer:
            break;
          case nanommo::Rejoins::kTown:
            to = bot.land() != 0 ? InTown() : "";
            summon = !to.empty();
            break;
          case nanommo::Rejoins::kWaits:
            summon = false;
            break;
        }
      }
      const std::size_t turns = TurnsOf(i);
      const uint32_t rival =
          turns == 0 ? 0
                     : nanommo::RivalFaction(content_,
                                             bot.SeenFaction(streamer_), turns);
      const bool sides = !sided_.contains(&bot) && (turns == 0 || rival != 0);
      if (!sides && !summon) {
        continue;
      }
      nanommo::protocol::Input input;
      if (sides) {
        sided_.insert(&bot);
        input.mutable_side()->set_name(bot.name());
        if (turns == 0) {
          input.mutable_side()->set_with(streamer_);
        } else {
          input.mutable_side()->set_faction(rival);
          nanommo::protocol::Input alone;
          alone.mutable_party()->set_leave(true);
          bot.Act(alone);
        }
      }
      if (summon) {
        summoned_[bot.name()] = now;
        input.mutable_summon()->set_name(bot.name());
        input.mutable_summon()->set_to(to);
      }
      bots_[0]->Act(input);
      std::cout << "nanommo bot: " << bot.name()
                << (summon       ? " summoned to "
                    : turns == 0 ? " sides with "
                                 : " sides against ")
                << to << std::endl;
    }
  }

  // A character in the first land, or an empty name.
  std::string InTown() const {
    for (std::size_t i = 1; i < bots_.size(); ++i) {
      if (bots_[i]->connected() && bots_[i]->land() == 0 &&
          !bots_[i]->name().empty()) {
        return bots_[i]->name();
      }
    }
    return "";
  }

  // Places in the wing of the followed player.
  void Fly() {
    std::vector<nanommo::Candidate> wing;
    wing.reserve(bots_.size());
    for (const auto& bot : bots_) {
      wing.push_back(bot->Flyer());
    }
    nanommo::FillWing(wing, flyers_);
    for (std::size_t i = 0; i < bots_.size(); ++i) {
      bots_[i]->set_wing(wing[i].place);
    }
  }

  // Gives mounts with wings to as many as fly, and more for those whose turn
  // it is to go about. One at a time.
  //
  //   keeper  creates one ------> drops it ----.
  //   bot     is summoned to the keeper --> takes it, puts it in the slot
  void Saddle() {
    if (town_.empty() || keeper_.empty() || streamer_.empty() || flyers_ == 0 ||
        mount_ == 0 || bots_.empty() || !bots_[0]->connected() ||
        bots_[0]->name().empty()) {
      return;
    }
    nanommo::Bot& keeper = *bots_[0];
    const auto& bag = keeper.bag().bag();
    const auto held = std::ranges::find_if(
        bag, [this](const auto& slot) { return slot.second.item() == mount_; });
    nanommo::protocol::Input input;
    if (nanommo::Bot* bot = saddles_.empty() ? nullptr : Named(saddles_);
        bot != nullptr && bot->connected() && bot->fetches()) {
      if (!dropped_ && held != bag.end()) {
        *input.mutable_item()->mutable_drop() = nanommo::InBag(held->first);
        keeper.Act(input);
        dropped_ = true;
      }
      return;
    }
    if (!saddles_.empty()) {
      std::cout << "nanommo bot: " << saddles_
                << (Named(saddles_)->winged() ? " has" : " didn't get")
                << " a mount with wings" << std::endl;
      saddles_.clear();
      return;
    }
    const auto wanted = static_cast<std::ptrdiff_t>(
        std::ceil(static_cast<float>(flyers_) / std::max(share_, 0.25f)));
    if (std::ranges::count_if(bots_, &nanommo::Bot::winged,
                              [](const auto& bot) -> const nanommo::Bot& {
                                return *bot;
                              }) >= wanted) {
      return;
    }
    for (std::size_t i = 1; i < bots_.size(); ++i) {
      nanommo::Bot& bot = *bots_[i];
      if (!bot.connected() || bot.name().empty() || !bot.has_bag() ||
          bot.winged() || bot.marches() || !bot.guild().war().enemy().empty() ||
          saddled_[named_[i]] >= kSaddleTries) {
        continue;
      }
      // Another mount would have no place in a full bag.
      if (bot.bag().bag_size() >= static_cast<int>(nanommo::kBagSlots) &&
          bot.bag().worn().contains(nanommo::items::SLOT_MOUNT)) {
        continue;
      }
      ++saddled_[named_[i]];
      saddles_ = named_[i];
      dropped_ = bot.Holds(mount_) > 0;
      if (!dropped_) {
        if (held == bag.end()) {
          input.mutable_give()->set_item(
              content_.items.by_id.at(mount_).name());
          input.mutable_give()->set_count(1);
        }
        input.mutable_summon()->set_name(bot.name());
        keeper.Act(input);
      }
      bot.Fetch(mount_, std::chrono::steady_clock::now() + kSaddleFor);
      return;
    }
  }

  // Brings the bots that a battle calls to their heralds, a few per second,
  // since other lands have no herald and an island has no way down on foot.
  void Muster() {
    if (town_.empty() || keeper_.empty() || bots_.empty() ||
        !bots_[0]->connected()) {
      return;
    }
    nanommo::Bot& keeper = *bots_[0];
    const auto now = std::chrono::steady_clock::now();
    int brought = 0;
    for (std::size_t i = 1; i < bots_.size() && brought < kMusters; ++i) {
      nanommo::Bot& bot = *bots_[i];
      const std::optional<nanommo::Place> herald = bot.Called();
      if (!herald || bot.name().empty() ||
          now - called_[bot.name()] < kSummonEvery) {
        continue;
      }
      if (keeper.land() != 0) {
        // Teleports stay in the land, which takes a friend in the town.
        const auto there = std::ranges::find_if(bots_, [&](const auto& each) {
          return each.get() != &keeper && each->connected() &&
                 !each->name().empty() && each->land() == 0;
        });
        if (there == bots_.end()) {
          return;
        }
        nanommo::protocol::Input home;
        home.mutable_summon()->set_name(keeper_);
        home.mutable_summon()->set_to((*there)->name());
        keeper.Act(home);
      }
      called_[bot.name()] = now;
      ++brought;
      nanommo::protocol::Input input;
      input.mutable_teleport()->set_x_cm(
          static_cast<int32_t>((herald->x + kBesideHerald) * 100.0f));
      input.mutable_teleport()->set_z_cm(
          static_cast<int32_t>((herald->z + kBesideHerald) * 100.0f));
      input.mutable_summon()->set_name(bot.name());
      keeper.Act(input);
      std::cout << "nanommo bot: " << bot.name() << " called to the battle"
                << std::endl;
    }
    if (brought > 0) {
      nanommo::protocol::Input back;
      back.mutable_teleport()->set_x_cm(kKeeperX);
      back.mutable_teleport()->set_z_cm(kKeeperZ);
      keeper.Act(back);
    }
  }

  // By name hash, so a bot keeps the same guild. The keeper is in the first.
  std::size_t GuildOf(std::size_t bot) const {
    return bot == 0 ? 0 : Hash(named_[bot]) % guilds_.size();
  }

  std::size_t TurnsOf(std::size_t bot) const {
    if (bot == 0 || guilds_.empty()) {
      return 0;
    }
    // Without the part of the hash that picks the guild.
    return nanommo::TurnsFor(Hash(named_[bot]) / guilds_.size(), GuildOf(bot),
                             guilds_.size(), content_.factions.size());
  }

  // Called once per second, the server's limit for guild actions.
  void Enrol() {
    if (town_.empty() || keeper_.empty() || guilds_.empty() || bots_.empty() ||
        !bots_[0]->connected()) {
      return;
    }
    LeaveOthers();
    for (std::size_t k = 0; k < guilds_.size(); ++k) {
      Enrol(k);
    }
  }

  // Leaves a town guild that isn't the assigned one.
  void LeaveOthers() {
    const auto now = std::chrono::steady_clock::now();
    int leaving = 0;
    for (std::size_t i = 1; i < bots_.size() && leaving < kLeaveAtOnce; ++i) {
      nanommo::Bot& bot = *bots_[i];
      const std::string& in = bot.guild().name();
      if (!bot.connected() || in.empty() || in == guilds_[GuildOf(i)].name ||
          !bot.guild().war().enemy().empty() ||
          std::ranges::find(guilds_, in, &TownGuild::name) == guilds_.end() ||
          now - left_at_[bot.name()] < kAskAgain) {
        continue;
      }
      left_at_[bot.name()] = now;
      nanommo::protocol::Input input;
      input.mutable_guild()->set_leave(true);
      bot.Act(input);
      ++leaving;
      std::cout << "nanommo bot: " << bot.name() << " leaves " << in
                << std::endl;
    }
  }

  // The leader or an officer, else the first bot that can found the guild.
  nanommo::Bot* Recruiter(std::size_t guild) {
    nanommo::Bot* founder = nullptr;
    for (std::size_t i = 0; i < bots_.size(); ++i) {
      nanommo::Bot& bot = *bots_[i];
      if (!bot.connected() || bot.name().empty() || GuildOf(i) != guild) {
        continue;
      }
      if (bot.guild().name() == guilds_[guild].name &&
          bot.guild().rank() != nanommo::protocol::RANK_MEMBER) {
        return &bot;
      }
      if (founder == nullptr && bot.guild().name().empty()) {
        founder = &bot;
      }
    }
    return founder;
  }

  void Enrol(std::size_t k) {
    TownGuild& guild = guilds_[k];
    nanommo::Bot* recruiter = Recruiter(k);
    if (recruiter == nullptr) {
      return;
    }
    const auto now = std::chrono::steady_clock::now();
    nanommo::protocol::Input input;
    if (recruiter->guild().name().empty()) {
      if (now - guild.founded < kFoundAgain) {
        return;
      }
      if (!recruiter->has_bag()) {
        return;
      }
      const uint32_t price = content_.guilds.founding_gold();
      if (recruiter->bag().gold() < price) {
        if (recruiter->name() != keeper_) {
          return;
        }
        input.set_gold(price - recruiter->bag().gold());
      }
      guild.founded = now;
      input.mutable_guild()->set_create(guild.name);
    } else if (recruiter->guild().members_size() >= kMostMembers) {
      return;
    } else {
      for (std::size_t i = 1; i < bots_.size(); ++i) {
        const nanommo::Bot& bot = *bots_[i];
        if (!bot.connected() || bot.name().empty() || GuildOf(i) != k ||
            !bot.guild().name().empty() ||
            now - asked_in_[bot.name()] < kAskAgain ||
            std::ranges::any_of(
                recruiter->guild().members(),
                [&bot](const nanommo::protocol::GuildMember& member) {
                  return member.name() == bot.name();
                })) {
          continue;
        }
        asked_in_[bot.name()] = now;
        input.mutable_guild()->set_invite(bot.name());
        break;
      }
      if (!input.has_guild()) {
        return;
      }
    }
    recruiter->Act(input);
    std::cout << "nanommo bot: " << recruiter->name()
              << (input.guild().has_create()
                      ? " founds " + guild.name
                      : " asks " + input.guild().invite() + " into " +
                            guild.name)
              << std::endl;
  }

  void Add() {
    if (static_cast<int>(bots_.size()) >= count_) {
      adding_ = false;
      return;
    }
    adding_ = true;
    const int number = first_ + static_cast<int>(bots_.size());
    auto bot = MakeBot(number);
    const auto start = std::chrono::steady_clock::now();
    const absl::StatusOr<std::string> token =
        LogIn(login_, tls_, WhoIs(number));
    const auto now = std::chrono::steady_clock::now();
    metrics_.ObserveLogin(Outcome(token.status()), now - start);
    if (token.ok()) {
      bot->Start(server_, *token);
      retries_.push_back({.next = now + kGrace});
    } else {
      std::cerr << "nanommo bot: bot" << number
                << " couldn't log in: " << token.status() << "\n";
      retries_.push_back(
          {.next = now + nanommo::Backoff(0, random_), .failed = 1});
    }
    bots_.push_back(std::move(bot));
    timer_.expires_after(gap_);
    timer_.async_wait([this](std::error_code error) {
      if (!error) {
        Add();
      }
    });
  }

  // Reconnects bots after a handover. Uses the move's port alone, since the
  // servers share a host.
  void Follow() {
    int moved = 0;
    for (std::size_t i = 0; i < bots_.size(); ++i) {
      const std::optional<nanommo::protocol::Move>& move = bots_[i]->move();
      if (!move) {
        continue;
      }
      std::error_code error;
      // The servers listen on IPv4.
      const asio::ip::tcp::resolver::results_type next =
          asio::ip::tcp::resolver(io_).resolve(
              asio::ip::tcp::v4(), host_, std::to_string(move->port()), error);
      if (error) {
        std::cerr << "nanommo bot: couldn't find " << host_ << ": "
                  << error.message() << "\n";
        continue;
      }
      const std::string token = move->token();
      const int number = first_ + static_cast<int>(i);
      // Keep the old bot, since pending handlers refer to it.
      bots_[i]->Leave();
      left_.push_back({std::move(bots_[i]), std::chrono::steady_clock::now()});
      bots_[i] = MakeBot(number);
      bots_[i]->Start(next, token);
      ++moved;
    }
    if (moved > 0) {
      std::cout << "nanommo bot: " << moved << " bots moved" << std::endl;
    }
  }

  void Forget() {
    const auto now = std::chrono::steady_clock::now();
    std::erase_if(left_, [&](const Left& left) {
      if (now < left.at + kForgetAfter) {
        return false;
      }
      sided_.erase(left.bot.get());
      hidden_ = hidden_ == left.bot.get() ? nullptr : hidden_;
      return true;
    });
  }

  void Rejoin() {
    const auto now = std::chrono::steady_clock::now();
    int tried = 0;
    int rejoined = 0;
    for (std::size_t i = 0; i < bots_.size() && tried < kRejoinsPerSecond;
         ++i) {
      Retry& retry = retries_[i];
      if (bots_[i]->connected()) {
        retry = {.next = now + kGrace};
        continue;
      }
      if (bots_[i]->move() || now < retry.next || Out(i)) {
        continue;
      }
      ++tried;
      const int number = first_ + static_cast<int>(i);
      const auto start = std::chrono::steady_clock::now();
      const absl::StatusOr<std::string> token =
          LogIn(login_, tls_, WhoIs(number));
      metrics_.ObserveLogin(Outcome(token.status()),
                            std::chrono::steady_clock::now() - start);
      if (!token.ok()) {
        std::cerr << "nanommo bot: bot" << number
                  << " couldn't log in again: " << token.status() << "\n";
        retry.next = now + nanommo::Backoff(retry.failed++, random_);
        continue;
      }
      // Keep the old bot, as in Follow().
      bots_[i]->Leave();
      left_.push_back({std::move(bots_[i]), std::chrono::steady_clock::now()});
      bots_[i] = MakeBot(number);
      bots_[i]->Start(server_, *token);
      retry.next = now + kGrace;
      ++rejoined;
    }
    if (rejoined > 0) {
      std::cout << "nanommo bot: " << rejoined << " bots logged in again"
                << std::endl;
    }
  }

  void Report() {
    int connected = 0;
    for (const auto& bot : bots_) {
      connected += bot->connected() ? 1 : 0;
    }
    metrics_.SetConnected(connected);
    // After the count, since reconnecting takes a moment.
    Follow();
    Rejoin();
    Forget();
    if (++reports_ % kTownRead == 0) {
      ReadTown();
    }
    ReadCommands();
    Gather();
    Saddle();
    Fly();
    Muster();
    Enrol();
    if (connected != reported_) {
      std::cout << "nanommo bot: " << connected << " of " << count_
                << " bots connected" << std::endl;
      reported_ = connected;
    }
    report_.expires_after(std::chrono::seconds(1));
    report_.async_wait([this](std::error_code error) {
      if (!error) {
        Report();
      }
    });
  }

  void Look() {
    const int64_t now = nanommo::NowMicros();
    for (const auto& bot : bots_) {
      if (!bot->connected()) {
        continue;
      }
      for (const int64_t sent : bot->newest()) {
        if (sent > 0) {
          metrics_.ObserveAge(std::chrono::microseconds(now - sent));
        }
      }
    }
    frame_.expires_at(frame_.expiry() + kFrame);
    frame_.async_wait([this](std::error_code error) {
      if (!error) {
        Look();
      }
    });
  }

  asio::io_context& io_;
  asio::ssl::context& tls_;
  std::string login_;
  std::string host_;
  asio::ip::tcp::resolver::results_type server_;
  int count_;
  int first_;
  bool udp_;
  bool war_;
  bool campus_;
  // File of names, or empty.
  std::string town_;
  std::vector<std::string> named_;
  nanommo::Attendance attendance_;
  bool adding_ = false;
  std::string commands_;
  nanommo::TownCommands pending_;
  std::uintmax_t read_to_ = 0;
  const nanommo::Bot* hidden_ = nullptr;
  nanommo::protocol::Weather weather_ = nanommo::protocol::WEATHER_CLEAR;
  std::string streamer_ = nanommo::Setting("NANOMMO_TOWN_FOLLOW", "");
  std::string keeper_ = nanommo::Setting("NANOMMO_TOWN_KEEPER", "");
  const float follow_share_ = FollowShare();
  const int most_followers_ = MostFollowers();
  float share_ = follow_share_;
  int at_start_ = 0;
  uint32_t flyers_ = MostFlyers();
  /// Who is given a mount now, or empty, and tries so far by name.
  std::string saddles_;
  bool dropped_ = false;
  std::map<std::string, int> saddled_;
  std::vector<TownGuild> guilds_ =
      TownGuilds(nanommo::Setting("NANOMMO_TOWN_GUILD", ""));
  std::map<std::string, std::chrono::steady_clock::time_point> left_at_;
  std::map<std::string, std::chrono::steady_clock::time_point> asked_in_;
  std::set<const nanommo::Bot*> sided_;
  std::map<std::string, std::chrono::steady_clock::time_point> summoned_;
  std::chrono::steady_clock::time_point seen_ =
      std::chrono::steady_clock::now();
  std::chrono::steady_clock::time_point looked_;
  std::map<std::string, std::chrono::steady_clock::time_point> called_;
  int reports_ = 0;
  std::chrono::milliseconds gap_;
  nanommo::BotMetrics& metrics_;
  const nanommo::Content& content_;
  asio::steady_timer timer_;
  asio::steady_timer report_;
  asio::steady_timer frame_;
  std::vector<std::unique_ptr<nanommo::Bot>> bots_;
  struct Left {
    std::unique_ptr<nanommo::Bot> bot;
    std::chrono::steady_clock::time_point at;
  };
  std::vector<Left> left_;
  struct Retry {
    std::chrono::steady_clock::time_point next;
    int failed = 0;
  };
  std::vector<Retry> retries_;
  std::mt19937 random_;
  /// Item id of the mount that Saddle() gives.
  uint32_t mount_;
  int reported_ = 0;
};

}  // namespace

int main(int argc, char* argv[]) {
  const std::string login = argc > 1 ? argv[1] : "localhost";
  const std::string host = argc > 2 ? argv[2] : "localhost";
  int count = 100;
  int ramp_seconds = 10;
  int first = 1;
  if ((argc > 3 && !absl::SimpleAtoi(argv[3], &count)) ||
      (argc > 4 && !absl::SimpleAtoi(argv[4], &ramp_seconds)) ||
      (argc > 5 && !absl::SimpleAtoi(argv[5], &first))) {
    std::cerr << "nanommo bot: the number of bots, the ramp in seconds and the "
                 "first bot's number should be numbers\n";
    return 1;
  }
  const auto ramp = std::chrono::seconds(ramp_seconds);
  const std::string transport = argc > 6 ? argv[6] : "udp";
  const bool war = argc > 7 && std::string_view(argv[7]) == "war";
  // town <file> starts a bot per name in the file.
  const bool town = argc > 7 && std::string_view(argv[7]) == "town";
  // A town joins the battles as well.
  const bool campus =
      town || (argc > 7 && std::string_view(argv[7]) == "campus");
  if (town && argc < 9) {
    std::cerr << "nanommo bot: town takes the file of names after it\n";
    return 1;
  }
  const std::string names = town ? argv[8] : "";

  absl::StatusOr<asio::ssl::context> tls =
      nanommo::ClientTls(nanommo::FileSetting("NANOMMO_TLS_CA", "tls/ca.crt"));
  if (!tls.ok()) {
    std::cerr << "nanommo bot: " << tls.status() << "\n";
    return 1;
  }

  const absl::StatusOr<nanommo::Content> content = nanommo::ReadContent(
      nanommo::FileSetting("NANOMMO_CONTENT", "data", "content"));
  if (!content.ok()) {
    std::cerr << "nanommo bot: " << content.status() << "\n";
    return 1;
  }

  nanommo::BotMetrics metrics(transport);
  prometheus::Exposer exposer("0.0.0.0:" + std::to_string(kMetricsPort));
  exposer.RegisterCollectable(metrics.registry());

  asio::io_context io;
  asio::ip::tcp::resolver resolver(io);
  std::error_code error;
  // The servers listen on IPv4.
  const asio::ip::tcp::resolver::results_type server = resolver.resolve(
      asio::ip::tcp::v4(), host, std::to_string(kGamePort), error);
  if (error) {
    std::cerr << "nanommo bot: couldn't find " << host << ": "
              << error.message() << "\n";
    return 1;
  }
  std::cout << "nanommo bot: starting " << count << " bots against " << host
            << ", logging in on " << login << ", over " << ramp.count()
            << " s, from bot" << first << ", worlds over " << transport
            << (war ? ", at war" : "") << (campus ? ", to Campus Martius" : "")
            << (town ? ", strolling round town with the names in " + names : "")
            << std::endl;
  Swarm swarm(io, *tls, login, host, server, count, ramp, first,
              transport == "udp", war, campus, names, metrics, *content);

  asio::signal_set signals(io, SIGINT, SIGTERM);
  signals.async_wait([&io](std::error_code, int) { io.stop(); });
  io.run();
  std::cout << "nanommo bot: stopped" << std::endl;
  return 0;
}
