#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>  // NOLINT(build/c++17)
#include <fstream>
#include <iostream>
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
#include "common/protocol/settings.h"
#include "common/protocol/tls.h"
#include "common/protocol/version.h"
#include "tools/bot/backoff.h"
#include "tools/bot/bot.h"
#include "tools/bot/bot_metrics.h"
#include "tools/bot/town_commands.h"

namespace {

constexpr uint16_t kGamePort = 7777;
constexpr uint16_t kLoginPort = 7778;
constexpr uint16_t kMetricsPort = 9465;

// Sixty frames a second, near enough. Sixteen doesn't divide the tick's
// fifty, so the frames land all over the tick, like a client's would.
constexpr std::chrono::milliseconds kFrame(16);

// The world on kGamePort, which the bots play in.
constexpr char kWorld[] = "Ember";

// At war, how far either side of where new players come in each side waits,
// and how far apart its bots stand, in metres.
constexpr float kCamp = 8.0f;
constexpr float kSpacing = 1.5f;

// How long a bot that's logged in has to reach its world, and how long one
// that's lost its world takes to notice, before it logs in again.
constexpr std::chrono::seconds kGrace(5);

// The most bots that log in again each second, as each waits for the login
// server, and the swarm's other bots for it.
constexpr int kRejoinsPerSecond = 5;

// In a town, how far apart its bots log in, and how often, in seconds, its
// file is read again for names added to it.
constexpr std::chrono::milliseconds kTownGap(2000);
constexpr int kTownRead = 10;

// In a town, how long a bot hunts and challenges when it's asked to.
constexpr auto kHuntFor = std::chrono::minutes(2);
constexpr auto kChallengeFor = std::chrono::seconds(60);

constexpr auto kLostFor = std::chrono::seconds(5);
constexpr auto kSummonEvery = std::chrono::seconds(20);

// In a town with a guild, how long its keeper waits before it founds the guild
// again after a try, and before it asks a viewer in again, as an invitation
// runs out after a minute.
constexpr auto kFoundAgain = std::chrono::seconds(30);
constexpr auto kAskAgain = std::chrono::seconds(61);

// The wind a town's keeper sets, by its word, in metres a second from the
// west.
constexpr std::pair<std::string_view, float> kWinds[] = {
    {"calm", 0.0f}, {"breeze", 6.0f}, {"gale", 22.0f}};

// What a bot says when its viewer asks, by the word they ask with: words of
// ours, never theirs.
constexpr std::pair<std::string_view, std::string_view> kSayings[] = {
    {"hi", "Hi all!"}, {"gg", "GG!"},         {"wow", "Wow!"},
    {"lol", "Haha"},   {"hype", "Let's go!"}, {"bye", "Bye all!"},
};

// The login server's answer, or why there's none: it couldn't be reached, or
// it said no.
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

// A short, steady hash of a name, FNV-1a, which names its account.
uint32_t Hash(std::string_view text) {
  uint32_t hash = 2166136261u;
  for (const char c : text) {
    hash = (hash ^ static_cast<uint8_t>(c)) * 16777619u;
  }
  return hash;
}

// Who a bot plays as: its account, and its character's name and looks, which
// a character made before keeps.
struct Who {
  std::string account;
  std::string name;
  std::optional<nanommo::protocol::Looks> looks;
};

// Logs a bot in as `who`, making its account the first time, and its
// character in kWorld, and returns a token to enter as it.
absl::StatusOr<std::string> LogIn(const std::string& host,
                                  asio::ssl::context& tls, const Who& who) {
  nanommo::protocol::LoginRequest request;
  request.set_username(who.account);
  request.set_password("bot-password");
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
    // A name someone else has in the world gets a number after it, once.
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

// What came of a login, for the metrics.
// The names in a town's file, a name to a line, as a character's name can
// be: 3 to 16 letters, digits and underscores. Others are left out.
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
        random_(static_cast<uint32_t>(first)) {
    if (!town_.empty()) {
      // Its keeper first, a game master who changes the weather and the time
      // when asked, unseen, whom the servers' NANOMMO_GAME_MASTERS must name.
      if (!keeper_.empty()) {
        named_.push_back(keeper_);
      }
      for (std::string& name : ReadNames(town_)) {
        if (name != keeper_) {
          named_.push_back(std::move(name));
        }
      }
      // What viewers ask from here on, not before.
      commands_ = (std::filesystem::path(town_).parent_path() / "commands.txt")
                      .string();
      std::error_code ignored;
      read_to_ = std::filesystem::file_size(commands_, ignored);
      if (ignored) {
        read_to_ = 0;
      }
      count_ = static_cast<int>(named_.size());
      gap_ = kTownGap;
    }
    Add();
    Report();
    frame_.expires_after(kFrame);
    frame_.async_wait([this](std::error_code) { Look(); });
  }

 private:
  // At war, the bots with odd numbers are Red, and the even ones Blue, and the
  // first of each founds and leads it, and asks the rest of its side in.
  std::optional<nanommo::Side> SideOf(int number) const {
    if (!war_) {
      return std::nullopt;
    }
    const bool red = number % 2 == 1;
    nanommo::Side side{.guild = red ? "Red" : "Blue",
                       .enemy = red ? "Blue" : "Red"};
    // The side has every other bot, the first's half rounding up. Each waits
    // in lines of five, a metre and a half apart, eight metres either side of
    // where new players come in, until they're all in the guild.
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

  // Who bot `number` plays as: bot<number>, or in a town, the name of the
  // file in its place, under an account named after it, with looks of its
  // own.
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
    return {.account = account, .name = name, .looks = looks};
  }

  std::unique_ptr<nanommo::Bot> MakeBot(int number) {
    auto bot =
        std::make_unique<nanommo::Bot>(io_, tls_, static_cast<uint32_t>(number),
                                       udp_, content_, SideOf(number), campus_);
    bot->set_stroll(!town_.empty());
    bot->set_still(!keeper_.empty() && number == first_);
    if (!town_.empty() && (keeper_.empty() || number != first_)) {
      bot->set_joins(guild_);
    }
    if (!town_.empty() && !streamer_.empty() &&
        (keeper_.empty() || number != first_)) {
      bot->Follow(streamer_, std::chrono::steady_clock::time_point::max());
    }
    return bot;
  }

  // In a town, the names added to its file since it was last read, which
  // come in after the rest.
  void ReadTown() {
    if (town_.empty()) {
      return;
    }
    for (const std::string& name : ReadNames(town_)) {
      if (std::ranges::find(named_, name) == named_.end() && name != keeper_) {
        named_.push_back(name);
        std::cout << "nanommo bot: " << name << " comes to town" << std::endl;
      }
    }
    count_ = static_cast<int>(named_.size());
    if (!adding_) {
      Add();
    }
  }

  // In a town, the lines added to its file of commands since it was last
  // read, each "<name> <command> [<word>]", which the stream's watcher writes
  // from what its viewers ask in the chat, with words from its own lists.
  void ReadCommands() {
    if (town_.empty()) {
      return;
    }
    // The keeper hides as soon as it's in, each time it comes in.
    if (!keeper_.empty() && !bots_.empty() && bots_[0]->connected() &&
        hidden_ != bots_[0].get()) {
      nanommo::protocol::Input hide;
      hide.set_vanish(true);
      bots_[0]->Act(hide);
      hidden_ = bots_[0].get();
    }
    // What the keeper sees of the sky, when its weather changes, which says
    // the weather a viewer asked for came.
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
          // The handshake alone precedes the first world and skills.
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
      read_to_ = 0;  // The file was started again.
    }
    in.seekg(static_cast<std::streamoff>(read_to_));
    std::string line;
    while (std::getline(in, line)) {
      if (in.eof()) {
        break;  // A line still being written, read again next time.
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
    } else if (command == "wind" && keeper) {
      const auto wind =
          std::ranges::find(kWinds, std::string_view(word),
                            &std::pair<std::string_view, float>::first);
      if (wind == std::end(kWinds)) {
        return;
      }
      input.mutable_weather()->mutable_wind()->set_x(wind->second);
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
      back.mutable_teleport()->set_x_cm(-7850);
      back.mutable_teleport()->set_z_cm(-7350);
      input.mutable_teleport()->set_x_cm(static_cast<int32_t>(x * 100.0f));
      input.mutable_teleport()->set_z_cm(static_cast<int32_t>(z * 100.0f));
      input.mutable_summon()->set_name(streamer_);
      keeper->Act(input);
      keeper->Act(back);
    } else if (command == "follow" && bot && !streamer_.empty()) {
      bot->Follow(streamer_, std::chrono::steady_clock::time_point::max());
    } else if (command == "stroll" && bot) {
      bot->Follow("", now);
      bot->Hunt(now);
    } else if (command == "hunt" && bot) {
      bot->Hunt(now + kHuntFor);
    } else if (command == "duel" && bot) {
      // Another viewer's character in the town, at random.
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
    for (std::size_t i = 1; i < bots_.size(); ++i) {
      const nanommo::Bot& bot = *bots_[i];
      if (!bot.connected() || bot.name().empty()) {
        continue;
      }
      const bool summon =
          bot.lost() >= kLostFor && now - summoned_[bot.name()] >= kSummonEvery;
      if (!sided_.insert(&bot).second && !summon) {
        continue;
      }
      nanommo::protocol::Input input;
      input.mutable_side()->set_name(bot.name());
      input.mutable_side()->set_with(streamer_);
      if (summon) {
        summoned_[bot.name()] = now;
        input.mutable_summon()->set_name(bot.name());
        input.mutable_summon()->set_to(streamer_);
      }
      bots_[0]->Act(input);
      std::cout << "nanommo bot: " << bot.name()
                << (summon ? " summoned to " : " sides with ") << streamer_
                << std::endl;
    }
  }

  // In a town with a guild, its keeper founds it and leads it, and asks the
  // viewers' characters in as they come, one a second, as the server lets a
  // player do one thing a second about guilds. A character in another guild
  // stays in it.
  void Enrol() {
    if (town_.empty() || keeper_.empty() || guild_.empty() || bots_.empty() ||
        !bots_[0]->connected()) {
      return;
    }
    nanommo::Bot& keeper = *bots_[0];
    const nanommo::protocol::Guild& guild = keeper.guild();
    const auto now = std::chrono::steady_clock::now();
    nanommo::protocol::Input input;
    if (guild.name().empty()) {
      if (now - founded_ < kFoundAgain) {
        return;
      }
      founded_ = now;
      input.mutable_guild()->set_create(guild_);
    } else if (guild.name() == guild_) {
      for (std::size_t i = 1; i < bots_.size(); ++i) {
        const nanommo::Bot& bot = *bots_[i];
        if (!bot.connected() || bot.name().empty() ||
            !bot.guild().name().empty() ||
            now - asked_in_[bot.name()] < kAskAgain ||
            std::ranges::any_of(
                guild.members(),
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
    } else {
      return;
    }
    keeper.Act(input);
    std::cout << "nanommo bot: " << keeper_
              << (input.guild().has_create()
                      ? " founds " + guild_
                      : " asks " + input.guild().invite() + " into " + guild_)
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

  // A bot whose world hands its players over goes to the world's next
  // instance, as a client does, with the move's token. Bots play against a
  // single machine, so the bot keeps its host, and takes the move's port.
  void Follow() {
    int moved = 0;
    for (std::size_t i = 0; i < bots_.size(); ++i) {
      const std::optional<nanommo::protocol::Move>& move = bots_[i]->move();
      if (!move) {
        continue;
      }
      std::error_code error;
      // IPv4, which the servers listen on, as LogIn looks up.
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
      // The bot before stays until we stop, as its handlers may be waiting
      // on its sockets.
      bots_[i]->Leave();
      left_.push_back(std::move(bots_[i]));
      bots_[i] = MakeBot(number);
      bots_[i]->Start(next, token);
      ++moved;
    }
    if (moved > 0) {
      std::cout << "nanommo bot: " << moved << " bots moved" << std::endl;
    }
  }

  // A bot that lost its world, say to a world stalled past its leases, or
  // failed to log in, logs in again as a player would, after a wait doubling
  // per failure, a few a second at most.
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
      if (bots_[i]->move() || now < retry.next) {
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
      // The bot before stays until we stop, as its handlers may be waiting
      // on its sockets.
      bots_[i]->Leave();
      left_.push_back(std::move(bots_[i]));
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
    // After the count, as a bot that moves takes a moment to connect again.
    Follow();
    Rejoin();
    if (++reports_ % kTownRead == 0) {
      ReadTown();
    }
    ReadCommands();
    Gather();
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
  // A town's file of names, and the names read from it, in the order they
  // came, or none.
  std::string town_;
  std::vector<std::string> named_;
  bool adding_ = false;
  // Its file of commands, how far it has been read, the keeper as it last
  // hid, the player a bot follows when asked, and the keeper's name, from
  // the settings, without which the weather and the time stay as they are.
  std::string commands_;
  nanommo::TownCommands pending_;
  std::uintmax_t read_to_ = 0;
  const nanommo::Bot* hidden_ = nullptr;
  nanommo::protocol::Weather weather_ = nanommo::protocol::WEATHER_CLEAR;
  std::string streamer_ = nanommo::Setting("NANOMMO_TOWN_FOLLOW", "");
  std::string keeper_ = nanommo::Setting("NANOMMO_TOWN_KEEPER", "");
  // The guild the keeper leads and the viewers' characters join, when it has
  // one, when it last tried to found it, and when it last asked each in.
  std::string guild_ = nanommo::Setting("NANOMMO_TOWN_GUILD", "");
  std::chrono::steady_clock::time_point founded_;
  std::map<std::string, std::chrono::steady_clock::time_point> asked_in_;
  std::set<const nanommo::Bot*> sided_;
  std::map<std::string, std::chrono::steady_clock::time_point> summoned_;
  int reports_ = 0;
  std::chrono::milliseconds gap_;
  nanommo::BotMetrics& metrics_;
  const nanommo::Content& content_;
  asio::steady_timer timer_;
  asio::steady_timer report_;
  asio::steady_timer frame_;
  std::vector<std::unique_ptr<nanommo::Bot>> bots_;
  std::vector<std::unique_ptr<nanommo::Bot>> left_;
  // When each bot, by its place in bots_, may log in again, and how many of
  // its tries have failed in a row.
  struct Retry {
    std::chrono::steady_clock::time_point next;
    int failed = 0;
  };
  std::vector<Retry> retries_;
  std::mt19937 random_;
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
  // war sends the bots to war, in two guilds, and campus to Campus Martius,
  // each with its faction, while it's open.
  const bool war = argc > 7 && std::string_view(argv[7]) == "war";
  const bool campus = argc > 7 && std::string_view(argv[7]) == "campus";
  // town <file> has a bot for each name in the file, which strolls round the
  // first land's town, and the file is read again for names added to it.
  const bool town = argc > 7 && std::string_view(argv[7]) == "town";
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
  // IPv4, which the servers listen on, as LogIn looks up.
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
