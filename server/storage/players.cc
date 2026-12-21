#include "server/storage/players.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "google/protobuf/util/json_util.h"

#include "common/content/items.h"
#include "common/protocol/messages.h"
#include "common/terrain/lands.h"
#include "server/telemetry/tracing.h"
#include "server/world/inventory.h"

namespace nanommo {

namespace {

constexpr char kUnsaved[] = "players:unsaved";
// Players whose bags changed, who are in kUnsaved too.
constexpr char kItemsUnsaved[] = "items:unsaved";
// The batch on its way to MySQL, kept until it's there for a retry.
constexpr char kSaving[] = "players:saving";
constexpr char kItemsSaving[] = "items:saving";
constexpr char kTrades[] = "trades";
constexpr char kWarKills[] = "war_kills";

std::string Key(const std::string& world, uint32_t id) {
  return absl::StrCat("player:", world, ":", id);
}

// Names the instance of the world that plays them.
std::string LeaseKey(const std::string& world, uint32_t id) {
  return absl::StrCat("playing:", world, ":", id);
}

// The world's counter, which each lease takes its fencing number from.
std::string FencingKey(const std::string& world) {
  return absl::StrCat("fencing:", world);
}

std::set<uint32_t> Leased(const std::vector<std::string>& keys) {
  std::set<uint32_t> players;
  for (const std::string& key : keys) {
    uint32_t id = 0;
    if (absl::SimpleAtoi(std::string_view(key).substr(key.rfind(':') + 1),
                         &id)) {
      players.insert(id);
    }
  }
  return players;
}

// Takes the lease in KEYS[1] for instance ARGV[1] for ARGV[2] ms, or renews it.
// A number from KEYS[2] goes to a lease that's taken.
constexpr char kTake[] = R"lua(
local lease = redis.call('GET', KEYS[1])
if not lease then
  lease = ARGV[1] .. ' ' .. redis.call('INCR', KEYS[2])
  redis.call('SET', KEYS[1], lease, 'PX', ARGV[2])
elseif string.sub(lease, 1, #ARGV[1] + 1) == ARGV[1] .. ' ' then
  redis.call('PEXPIRE', KEYS[1], ARGV[2])
end
return lease
)lua";

// Renews the leases in KEYS for ARGV[1] ms, and returns those that changed.
constexpr char kRenew[] = R"lua(
local lost = {}
for i, key in ipairs(KEYS) do
  if redis.call('GET', key) == ARGV[i + 1] then
    redis.call('PEXPIRE', key, ARGV[1])
  else
    lost[#lost + 1] = key
  end
end
return lost
)lua";

// Deletes the lease in KEYS[1] if it's still ARGV[1].
constexpr char kRelease[] = R"lua(
if redis.call('GET', KEYS[1]) == ARGV[1] then
  return redis.call('DEL', KEYS[1])
end
return 0
)lua";

// Hands the leases in KEYS, past the counter, to instance ARGV[1] for ARGV[2]
// ms, and returns those it handed.
constexpr char kPass[] = R"lua(
local passed = {}
for i = 2, #KEYS do
  if redis.call('GET', KEYS[i]) == ARGV[i + 1] then
    local lease = ARGV[1] .. ' ' .. redis.call('INCR', KEYS[1])
    redis.call('SET', KEYS[i], lease, 'PX', ARGV[2])
    passed[#passed + 1] = KEYS[i]
  end
end
return passed
)lua";

// Moves up to ARGV[1] players from KEYS[1] to KEYS[2], and returns them.
constexpr char kTakeBatch[] = R"lua(
local taken = redis.call('SPOP', KEYS[1], ARGV[1])
if #taken > 0 then
  redis.call('SADD', KEYS[2], unpack(taken))
end
return taken
)lua";

// How many members the two sets have between them, each counted once.
constexpr char kCountUnion[] = R"lua(
return #redis.call('SUNION', KEYS[1], KEYS[2])
)lua";

// "bag 0" to "bag 35", or the slot that's worn, such as "main hand".
std::string PlaceName(const protocol::Place& place) {
  return place.has_bag() ? absl::StrCat("bag ", place.bag())
                         : std::string(SlotName(place.worn()));
}

absl::StatusOr<protocol::Place> PlaceNamed(std::string_view name) {
  uint32_t slot = 0;
  if (name.starts_with("bag ") && absl::SimpleAtoi(name.substr(4), &slot)) {
    return InBag(slot);
  }
  for (int worn = items::Slot_MIN; worn <= items::Slot_MAX; ++worn) {
    if (items::Slot_IsValid(worn) &&
        SlotName(static_cast<items::Slot>(worn)) == name) {
      return Worn(static_cast<items::Slot>(worn));
    }
  }
  return absl::InternalError(
      absl::StrCat("an item saved in ", name, ", which isn't a place we know"));
}

// What a stack has past its item and count, as JSON, or an empty string.
std::string StateOf(const items::Stack& stack) {
  items::Stack state = stack;
  state.clear_item();
  state.clear_count();
  std::string json;
  if (state.ByteSizeLong() == 0 ||
      !google::protobuf::util::MessageToJsonString(state, &json).ok()) {
    return "";
  }
  return json;
}

std::string GaveOf(protocol::TradeSide side) {
  side.clear_ready();
  std::string json;
  google::protobuf::util::MessageToJsonString(side, &json).IgnoreError();
  return json;
}

std::string FieldOf(const Redis::Entry& entry, std::string_view name) {
  for (std::size_t i = 0; i + 1 < entry.fields.size(); i += 2) {
    if (entry.fields[i] == name) {
      return entry.fields[i + 1];
    }
  }
  return "";
}

// Under the oldest trade's trace, with links to the others.
Span StartSavingTrades(const std::vector<Redis::Entry>& trades,
                       absl::Time read) {
  std::vector<SpanContext> published;
  for (const Redis::Entry& trade : trades) {
    if (const absl::StatusOr<SpanContext> context =
            ParseTraceparent(FieldOf(trade, "traceparent"));
        context.ok()) {
      published.push_back(*context);
    }
  }
  if (published.empty()) {
    return Span();
  }
  Span span =
      StartSpan("save trades", SpanKind::kConsumer, published.front(), read);
  for (std::size_t i = 1; i < published.size(); ++i) {
    span.AddLink(published[i]);
  }
  span.SetAttribute("messaging.system", "redis");
  span.SetAttribute("messaging.destination.name", kTrades);
  span.SetAttribute("messaging.batch.message_count",
                    static_cast<int64_t>(trades.size()));
  return span;
}

// "3,7,1001=Fire Ring", with the name of a designed one.
std::string SkillsOf(const Progress& progress) {
  return absl::StrJoin(progress.skills, ",",
                       [&progress](std::string* out, uint32_t skill) {
                         absl::StrAppend(out, skill);
                         if (const auto design = progress.designs.find(skill);
                             design != progress.designs.end()) {
                           absl::StrAppend(out, "=", design->second);
                         }
                       });
}

protocol::Quests QuestsOf(const Progress& progress) {
  protocol::Quests quests;
  quests.mutable_on()->insert(progress.quests.begin(), progress.quests.end());
  quests.mutable_done()->Add(progress.quests_done.begin(),
                             progress.quests_done.end());
  quests.mutable_flags()->Add(progress.flags.begin(), progress.flags.end());
  quests.mutable_professions()->insert(progress.professions.begin(),
                                       progress.professions.end());
  quests.set_revision(progress.quests_revision);
  return quests;
}

// State from a later server that this one doesn't know is left out.
absl::StatusOr<protocol::Inventory> BagOf(const Result& rows,
                                          const std::string& revision,
                                          const std::string& gold) {
  protocol::Inventory bag;
  uint32_t number = 0;
  if (!revision.empty() && !absl::SimpleAtoi(revision, &number)) {
    return absl::InternalError("a saved revision that isn't a number");
  }
  bag.set_revision(number);
  uint32_t coins = 0;
  if (!gold.empty() && !absl::SimpleAtoi(gold, &coins)) {
    return absl::InternalError("a saved gold that isn't a number");
  }
  bag.set_gold(coins);
  google::protobuf::util::JsonParseOptions options;
  options.ignore_unknown_fields = true;
  for (const std::vector<std::string>& row : rows.rows) {
    const absl::StatusOr<protocol::Place> place = PlaceNamed(row[0]);
    if (!place.ok()) {
      return place.status();
    }
    items::Stack stack;
    if (!row[3].empty() &&
        !google::protobuf::util::JsonStringToMessage(row[3], &stack, options)
             .ok()) {
      return absl::InternalError("a saved item whose state isn't a stack's");
    }
    uint32_t item = 0;
    uint32_t count = 0;
    if (!absl::SimpleAtoi(row[1], &item) || !absl::SimpleAtoi(row[2], &count)) {
      return absl::InternalError("a saved item that isn't numbers");
    }
    stack.set_item(item);
    stack.set_count(count);
    auto& slots = place->has_bag() ? *bag.mutable_bag() : *bag.mutable_worn();
    slots[place->has_bag() ? place->bag()
                           : static_cast<uint32_t>(place->worn())] =
        std::move(stack);
  }
  return bag;
}

}  // namespace

absl::StatusOr<Player> Players::Load(const std::string& world, uint32_t id) {
  Span span = StartChildSpan("load player", SpanKind::kInternal);
  // A character in another world is no player of this one's.
  const absl::StatusOr<Result> result = database_.Run(
      "SELECT name, x_mm, z_mm, experience, health, land, items_revision, "
      "quests, "
      "gold, build, skin, hair_color, hair, shirt, faction FROM players "
      "WHERE id = ? AND world = ?",
      {std::to_string(id), world});
  if (!result.ok()) {
    return result.status();
  }
  if (result->rows.empty()) {
    return absl::NotFoundError(
        absl::StrCat("no character ", id, " in ", world));
  }
  const std::vector<std::string>& row = result->rows.front();
  Player player{.name = row[0]};
  // Looks are in MySQL alone. A character from before them has none.
  if (!row[9].empty()) {
    protocol::Looks looks;
    uint32_t build = 0;
    uint32_t skin = 0;
    uint32_t hair_color = 0;
    uint32_t hair = 0;
    if (!absl::SimpleAtoi(row[9], &build) ||
        !absl::SimpleAtoi(row[10], &skin) ||
        !absl::SimpleAtoi(row[11], &hair_color) ||
        !absl::SimpleAtoi(row[12], &hair)) {
      return absl::InternalError("looks that aren't numbers");
    }
    looks.set_build(build);
    looks.set_skin(skin);
    looks.set_hair_color(hair_color);
    looks.set_hair(hair);
    // Empty for a character from before there was a color to choose.
    uint32_t shirt = 0;
    if (!row[13].empty()) {
      if (!absl::SimpleAtoi(row[13], &shirt)) {
        return absl::InternalError("looks that aren't numbers");
      }
      looks.set_shirt(shirt);
    }
    player.looks = looks;
  }
  std::vector<std::string> saved(row.begin() + 1, row.begin() + 6);
  const absl::StatusOr<Result> skills =
      database_.Run("SELECT skill, name FROM player_skills WHERE player = ?",
                    {std::to_string(id)});
  if (!skills.ok()) {
    return skills.status();
  }
  std::vector<std::string> known;
  for (const std::vector<std::string>& skill : skills->rows) {
    known.push_back(skill[1].empty() ? skill[0]
                                     : absl::StrCat(skill[0], "=", skill[1]));
  }
  saved.push_back(absl::StrJoin(known, ","));
  const absl::StatusOr<Result> items = database_.Run(
      "SELECT place, item, count, state FROM player_items WHERE player = ?",
      {std::to_string(id)});
  if (!items.ok()) {
    return items.status();
  }
  absl::StatusOr<protocol::Inventory> bag = BagOf(*items, row[6], row[8]);
  if (!bag.ok()) {
    return bag.status();
  }
  protocol::Quests quests;
  google::protobuf::util::JsonParseOptions options;
  options.ignore_unknown_fields = true;
  if (!row[7].empty() &&
      !google::protobuf::util::JsonStringToMessage(row[7], &quests, options)
           .ok()) {
    return absl::InternalError("saved quests that aren't any");
  }

  const absl::StatusOr<std::vector<std::vector<std::string>>> newer =
      redis_.Pipeline(
          {{"HMGET", Key(world, id), "x_mm", "z_mm", "experience", "health",
            "land", "skills", "items", "quests", "faction"}});
  if (!newer.ok()) {
    return newer.status();
  }
  const std::vector<std::string>& hash = newer->front();
  if (!hash[0].empty()) {
    saved.assign(hash.begin(), hash.begin() + 6);
  }
  // A hash without the bag is from before bags, and then MySQL's is the newest.
  if (!hash[6].empty() && !bag->ParseFromString(hash[6])) {
    return absl::InternalError("a saved bag that isn't one");
  }
  if (!hash[7].empty() && !quests.ParseFromString(hash[7])) {
    return absl::InternalError("saved quests that aren't any");
  }
  player.quests = {quests.on().begin(), quests.on().end()};
  player.quests_done = {quests.done().begin(), quests.done().end()};
  player.flags = {quests.flags().begin(), quests.flags().end()};
  player.professions = {quests.professions().begin(),
                        quests.professions().end()};
  player.quests_revision = quests.revision();
  // In Redis until the saver has taken it to MySQL.
  const std::string& faction = !row[14].empty() ? row[14] : hash[8];
  if (!faction.empty() && !absl::SimpleAtoi(faction, &player.faction)) {
    return absl::InternalError("a saved faction that isn't a number");
  }
  player.inventory = Inventory(*std::move(bag));
  int32_t x_mm = 0;
  int32_t z_mm = 0;
  if (!absl::SimpleAtoi(saved[0], &x_mm) ||
      !absl::SimpleAtoi(saved[1], &z_mm) ||
      !absl::SimpleAtoi(saved[2], &player.experience)) {
    return absl::InternalError("a saved player that isn't numbers");
  }
  player.x = Coordinate::FromMillimetres(x_mm);
  player.z = Coordinate::FromMillimetres(z_mm);
  if (!saved[3].empty() && !absl::SimpleAtoi(saved[3], &player.health)) {
    return absl::InternalError("a saved health that isn't a number");
  }
  player.land = LandNamed(saved[4]);
  for (const std::string_view skill :
       absl::StrSplit(saved[5], ',', absl::SkipEmpty())) {
    const std::pair<std::string_view, std::string_view> named =
        absl::StrSplit(skill, absl::MaxSplits('=', 1));
    uint32_t id = 0;
    if (!absl::SimpleAtoi(named.first, &id)) {
      return absl::InternalError("a saved skill that isn't a number");
    }
    player.skills.insert(id);
    if (!named.second.empty()) {
      player.designs[id] = named.second;
    }
  }
  return player;
}

absl::StatusOr<std::string> Players::Lease(const std::string& world,
                                           uint32_t id,
                                           const std::string& instance) {
  Span span = StartChildSpan("lease player", SpanKind::kInternal);
  absl::StatusOr<std::string> lease = redis_.Command(
      {"EVAL", kTake, "2", LeaseKey(world, id), FencingKey(world), instance,
       absl::StrCat(kLease.count())});
  if (!lease.ok()) {
    return lease.status();
  }
  const std::string_view holder =
      std::string_view(*lease).substr(0, lease->rfind(' '));
  if (holder != instance) {
    return absl::FailedPreconditionError(
        absl::StrCat("they're playing on ", holder));
  }
  return lease;
}

absl::StatusOr<std::set<uint32_t>> Players::Renew(
    const std::string& world, const std::map<uint32_t, std::string>& leases) {
  if (leases.empty()) {
    return std::set<uint32_t>();
  }
  std::vector<std::string> eval = {"EVAL", kRenew, absl::StrCat(leases.size())};
  for (const auto& [id, lease] : leases) {
    eval.push_back(LeaseKey(world, id));
  }
  eval.push_back(absl::StrCat(kLease.count()));
  for (const auto& [id, lease] : leases) {
    eval.push_back(lease);
  }
  const absl::StatusOr<std::vector<std::vector<std::string>>> lost =
      redis_.Pipeline({eval});
  if (!lost.ok()) {
    return lost.status();
  }
  return Leased(lost->front());
}

absl::Status Players::Release(const std::string& world, uint32_t id,
                              const std::string& lease) {
  return redis_.Command({"EVAL", kRelease, "1", LeaseKey(world, id), lease})
      .status();
}

absl::StatusOr<std::set<uint32_t>> Players::Pass(
    const std::string& world, const std::map<uint32_t, std::string>& leases,
    const std::string& next) {
  Span span = StartChildSpan("pass leases", SpanKind::kInternal);
  std::vector<std::string> eval = {
      "EVAL", kPass, absl::StrCat(leases.size() + 1), FencingKey(world)};
  for (const auto& [id, lease] : leases) {
    eval.push_back(LeaseKey(world, id));
  }
  eval.insert(eval.end(), {next, absl::StrCat(kLease.count())});
  for (const auto& [id, lease] : leases) {
    eval.push_back(lease);
  }
  const absl::StatusOr<std::vector<std::vector<std::string>>> passed =
      redis_.Pipeline({eval});
  if (!passed.ok()) {
    return passed.status();
  }
  return Leased(passed->front());
}

absl::StatusOr<std::set<uint32_t>> Players::Save(
    const std::string& world, const std::map<uint32_t, Progress>& changed,
    const std::map<uint32_t, protocol::Inventory>& bags,
    const std::map<uint32_t, std::string>& leases,
    const std::optional<Traded>& traded, const std::vector<WarKill>& kills) {
  if (changed.empty() && !traded && kills.empty()) {
    return std::set<uint32_t>();
  }
  Span span = StartChildSpan("save players", SpanKind::kInternal);
  std::vector<std::vector<std::string>> commands;
  std::vector<std::string> unsaved = {"SADD", kUnsaved};
  std::vector<std::string> items_unsaved = {"SADD", kItemsUnsaved};
  for (const auto& [id, progress] : changed) {
    const std::string faction =
        progress.faction != 0 ? absl::StrCat(progress.faction) : "";
    std::vector<std::string>& hset =
        commands.emplace_back(std::vector<std::string>{
            "HSET",       Key(world, id),
            "world",      world,
            "player",     absl::StrCat(id),
            "x_mm",       absl::StrCat(progress.x.millimetres()),
            "z_mm",       absl::StrCat(progress.z.millimetres()),
            "experience", absl::StrCat(progress.experience),
            "health",     absl::StrCat(progress.health),
            "land",       Lands()[progress.land].name,
            "weapon",     absl::StrCat(progress.weapon),
            "skills",     SkillsOf(progress),
            "quests",     QuestsOf(progress).SerializeAsString(),
            "faction",    faction});
    unsaved.push_back(Key(world, id));
    if (const auto bag = bags.find(id); bag != bags.end()) {
      hset.insert(hset.end(), {"items", bag->second.SerializeAsString()});
      items_unsaved.push_back(Key(world, id));
    }
  }
  if (unsaved.size() > 2) {
    commands.push_back(unsaved);
  }
  if (items_unsaved.size() > 2) {
    commands.push_back(items_unsaved);
  }
  // The saver takes a trade's record and its bags to MySQL together.
  const Span publishing =
      traded ? StartChildSpan("publish trade", SpanKind::kProducer) : Span();
  if (traded) {
    std::vector<std::string>& added =
        commands.emplace_back(std::vector<std::string>{
            "XADD", kTrades, "*", "id", traded->id, "world", world, "player",
            absl::StrCat(traded->player), "player_gave",
            GaveOf(traded->player_gave), "partner",
            absl::StrCat(traded->partner), "partner_gave",
            GaveOf(traded->partner_gave)});
    if (publishing.recording()) {
      added.insert(added.end(),
                   {"traceparent", Traceparent(publishing.context())});
    }
  }
  for (const WarKill& kill : kills) {
    commands.push_back(
        {"XADD", kWarKills, "*", "id", kill.id, "war", absl::StrCat(kill.war),
         "world", world, "killer", absl::StrCat(kill.killer), "victim",
         absl::StrCat(kill.victim), "guild", absl::StrCat(kill.guild)});
  }
  // Another instance that has taken a player saves them from then on.
  std::map<std::string, std::string> holding;
  for (const auto& [id, lease] : leases) {
    holding[LeaseKey(world, id)] = lease;
  }
  const absl::StatusOr<std::vector<std::string>> lost =
      redis_.TransactionIf(holding, commands);
  if (!lost.ok()) {
    return lost.status();
  }
  return Leased(*lost);
}

absl::Status Players::PutBack() {
  // The union keeps players marked unsaved again since.
  return redis_.Transaction(
      {{"SUNIONSTORE", kUnsaved, kUnsaved, kSaving},
       {"DEL", kSaving},
       {"SUNIONSTORE", kItemsUnsaved, kItemsUnsaved, kItemsSaving},
       {"DEL", kItemsSaving}});
}

absl::StatusOr<int> Players::Flush() {
  // A batch that an earlier flush took and couldn't save goes first.
  if (const absl::Status back = PutBack(); !back.ok()) {
    return back;
  }
  const absl::StatusOr<std::vector<std::vector<std::string>>> counts =
      redis_.Pipeline(
          {{"SCARD", kUnsaved}, {"XLEN", kTrades}, {"XLEN", kWarKills}});
  int left = 0;
  int trades_left = 0;
  int kills_left = 0;
  if (!counts.ok() || !absl::SimpleAtoi(counts->at(0).at(0), &left) ||
      !absl::SimpleAtoi(counts->at(1).at(0), &trades_left) ||
      !absl::SimpleAtoi(counts->at(2).at(0), &kills_left)) {
    return absl::UnavailableError("couldn't count the unsaved players");
  }
  int saved = 0;
  while (left > 0 || trades_left > 0 || kills_left > 0) {
    // Trades go first, with both players, whose bags go in with the record.
    std::vector<Redis::Entry> trades;
    const absl::Time read = absl::Now();
    if (trades_left > 0) {
      absl::StatusOr<std::vector<Redis::Entry>> oldest = redis_.Read(
          {"XREAD", "COUNT", absl::StrCat(std::min(trades_left, kBatch / 2)),
           "STREAMS", kTrades, "0-0"});
      if (!oldest.ok()) {
        return oldest.status();
      }
      trades = *std::move(oldest);
      trades_left =
          trades.empty() ? 0 : trades_left - static_cast<int>(trades.size());
    }
    std::vector<Redis::Entry> kills;
    if (kills_left > 0) {
      absl::StatusOr<std::vector<Redis::Entry>> oldest = redis_.Read(
          {"XREAD", "COUNT", absl::StrCat(std::min(kills_left, kBatch)),
           "STREAMS", kWarKills, "0-0"});
      if (!oldest.ok()) {
        return oldest.status();
      }
      kills = *std::move(oldest);
      kills_left =
          kills.empty() ? 0 : kills_left - static_cast<int>(kills.size());
    }
    const Span saving = StartSavingTrades(trades, read);
    std::vector<std::string> keys;
    const auto take = [&keys](const std::string& key) {
      if (std::ranges::find(keys, key) == keys.end()) {
        keys.push_back(key);
      }
    };
    for (const Redis::Entry& trade : trades) {
      for (const char* side : {"player", "partner"}) {
        uint32_t id = 0;
        if (absl::SimpleAtoi(FieldOf(trade, side), &id)) {
          take(Key(FieldOf(trade, "world"), id));
        }
      }
    }
    if (!keys.empty()) {
      std::vector<std::vector<std::string>> taken;
      taken.reserve(keys.size());
      for (const std::string& key : keys) {
        taken.push_back({"SMOVE", kUnsaved, kSaving, key});
      }
      const absl::StatusOr<std::vector<std::vector<std::string>>> moved =
          redis_.Pipeline(taken);
      if (!moved.ok()) {
        return moved.status();
      }
    }
    // Moved in one step, which marks one who changes after this unsaved again.
    const int room = std::min(left, kBatch - static_cast<int>(keys.size()));
    if (room > 0) {
      const absl::StatusOr<std::vector<std::vector<std::string>>> popped =
          redis_.Pipeline({{"EVAL", kTakeBatch, "2", kUnsaved, kSaving,
                            absl::StrCat(room)}});
      if (!popped.ok()) {
        return popped.status();
      }
      for (const std::string& key : popped->front()) {
        take(key);
      }
      left = popped->front().empty()
                 ? 0
                 : left - static_cast<int>(popped->front().size());
    }
    if (keys.empty() && kills.empty()) {
      break;
    }

    // Before the hash is read, or a bag that changes in between would be lost.
    std::vector<std::vector<std::string>> reads;
    reads.reserve(2 * keys.size());
    for (const std::string& key : keys) {
      reads.push_back({"SMOVE", kItemsUnsaved, kItemsSaving, key});
    }
    for (const std::string& key : keys) {
      reads.push_back({"HMGET", key, "world", "player", "x_mm", "z_mm",
                       "experience", "health", "land", "weapon", "skills",
                       "items", "quests", "faction"});
    }
    const absl::StatusOr<std::vector<std::vector<std::string>>> replies =
        redis_.Pipeline(reads);
    if (!replies.ok()) {
      return replies.status();
    }

    // An update, which leaves a character deleted since deleted.
    std::string sql = "UPDATE players JOIN (VALUES ";
    std::vector<std::string> values;
    int rows = 0;
    // IGNORE, as one row that MySQL refuses would hold back the batch.
    std::string skills_sql =
        "INSERT IGNORE INTO player_skills (player, skill, name) VALUES ";
    std::vector<std::string> skill_values;
    std::string gone_sql = "DELETE FROM player_items WHERE player IN (";
    std::vector<std::string> gone_values;
    std::vector<std::string> item_values;
    for (std::size_t i = 0; i < keys.size(); ++i) {
      const bool bag_changed = (*replies)[i] == std::vector<std::string>{"1"};
      const std::vector<std::string>& hash = (*replies)[keys.size() + i];
      // The hash is gone, or is from before characters.
      if (hash[0].empty() || hash[1].empty()) {
        continue;
      }
      // Fields a hash is too old for are empty, and go in as NULL.
      absl::StrAppend(&sql, rows == 0 ? "" : ", ",
                      "ROW(?, ?, NULLIF(?, ''), NULLIF(?, ''), ?, "
                      "NULLIF(?, ''), "
                      "COALESCE(NULLIF(?, ''), 'Meadows'), NULLIF(?, ''), "
                      "NULLIF(?, ''), NULLIF(?, ''), NULLIF(?, ''), "
                      "NULLIF(?, ''))");
      ++rows;
      const std::string& world = hash[0];
      const std::string& player = hash[1];
      values.insert(values.end(), {player, world});
      values.insert(values.end(), hash.begin() + 2, hash.begin() + 8);
      protocol::Inventory bag;
      if (!bag_changed || hash[9].empty() || !bag.ParseFromString(hash[9])) {
        values.insert(values.end(), {"", ""});
      } else {
        values.push_back(absl::StrCat(bag.revision()));
        values.push_back(absl::StrCat(bag.gold()));
        absl::StrAppend(&gone_sql, gone_values.empty() ? "" : ", ", "?");
        gone_values.push_back(player);
        const auto add = [&](const protocol::Place& place,
                             const items::Stack& stack) {
          item_values.insert(
              item_values.end(),
              {player, PlaceName(place), absl::StrCat(stack.item()),
               absl::StrCat(stack.count()), StateOf(stack)});
        };
        for (const auto& [slot, stack] : bag.bag()) {
          add(InBag(slot), stack);
        }
        for (const auto& [slot, stack] : bag.worn()) {
          add(Worn(static_cast<items::Slot>(slot)), stack);
        }
      }
      // A hash from before quests keeps MySQL's.
      protocol::Quests quests;
      std::string json;
      if (!hash[10].empty() && quests.ParseFromString(hash[10])) {
        google::protobuf::util::MessageToJsonString(quests, &json)
            .IgnoreError();
      }
      values.push_back(json);
      values.push_back(hash[11]);
      for (const std::string_view skill :
           absl::StrSplit(hash[8], ',', absl::SkipEmpty())) {
        const std::pair<std::string, std::string> named =
            absl::StrSplit(skill, absl::MaxSplits('=', 1));
        absl::StrAppend(&skills_sql, skill_values.empty() ? "" : ", ",
                        "(?, ?, NULLIF(?, ''))");
        skill_values.insert(skill_values.end(),
                            {player, named.first, named.second});
      }
    }
    // IGNORE skips a trade that an earlier try has put in MySQL already.
    std::string trades_sql =
        "INSERT IGNORE INTO trades (id, world, player, player_gave, partner, "
        "partner_gave, traded_at) VALUES ";
    std::vector<std::string> trade_values;
    std::vector<std::string> recorded = {"XDEL", kTrades};
    for (const Redis::Entry& trade : trades) {
      absl::StrAppend(&trades_sql, trade_values.empty() ? "" : ", ",
                      "(?, ?, ?, ?, ?, ?, FROM_UNIXTIME(? / 1000))");
      for (const char* field : {"id", "world", "player", "player_gave",
                                "partner", "partner_gave"}) {
        trade_values.push_back(FieldOf(trade, field));
      }
      trade_values.push_back(trade.id.substr(0, trade.id.find('-')));
      recorded.push_back(trade.id);
    }
    // IGNORE skips a kill that's in MySQL already, or whose war is gone.
    std::string kills_sql =
        "INSERT IGNORE INTO war_kills (id, war, world, killer, victim, guild, "
        "killed_at) VALUES ";
    std::vector<std::string> kill_values;
    std::vector<std::string> counted = {"XDEL", kWarKills};
    for (const Redis::Entry& kill : kills) {
      absl::StrAppend(&kills_sql, kill_values.empty() ? "" : ", ",
                      "(COALESCE(NULLIF(?, ''), ?), ?, ?, ?, ?, ?, "
                      "FROM_UNIXTIME(? / 1000))");
      kill_values.push_back(FieldOf(kill, "id"));
      kill_values.push_back(kill.id);
      for (const char* field : {"war", "world", "killer", "victim", "guild"}) {
        kill_values.push_back(FieldOf(kill, field));
      }
      kill_values.push_back(kill.id.substr(0, kill.id.find('-')));
      counted.push_back(kill.id);
    }
    if (rows == 0 && trades.empty() && kills.empty()) {
      redis_.Command({"DEL", kSaving, kItemsSaving}).IgnoreError();
      continue;
    }
    absl::StrAppend(
        &sql,
        ") AS saved (id, world, x_mm, z_mm, experience, health, land, weapon, "
        "items_revision, gold, quests, faction) "
        "ON players.id = saved.id AND players.world = saved.world "
        "SET players.x_mm = COALESCE(saved.x_mm, players.x_mm), "
        "players.z_mm = COALESCE(saved.z_mm, players.z_mm), "
        "players.experience = saved.experience, players.health = saved.health, "
        "players.land = saved.land, players.weapon = saved.weapon, "
        "players.items_revision = "
        "COALESCE(saved.items_revision, players.items_revision), "
        "players.gold = COALESCE(saved.gold, players.gold), "
        "players.quests = COALESCE(saved.quests, players.quests), "
        // A faction is for good, and is written where there's none.
        "players.faction = COALESCE(players.faction, saved.faction)");
    absl::StrAppend(&gone_sql, ")");
    // One transaction, or a failure between the two would empty a bag.
    const absl::Status written = database_.Transaction([&] {
      absl::StatusOr<Result> result =
          rows > 0 ? database_.Run(sql, values) : Result();
      // IGNORE skips the skills MySQL has already.
      if (result.ok() && !skill_values.empty()) {
        result = database_.Run(skills_sql, skill_values);
      }
      if (result.ok() && !gone_values.empty()) {
        result = database_.Run(gone_sql, gone_values);
      }
      // A statement takes up to 65,535 values, fewer than 500 full bags have.
      constexpr std::size_t kRowValues = 5;
      for (std::size_t first = 0; result.ok() && first < item_values.size();
           first += kItemRows * kRowValues) {
        const std::size_t last =
            std::min(item_values.size(), first + kItemRows * kRowValues);
        std::string items_sql =
            "INSERT IGNORE INTO player_items (player, place, item, "
            "count, state) VALUES ";
        for (std::size_t row = first; row < last; row += kRowValues) {
          absl::StrAppend(&items_sql, row == first ? "" : ", ",
                          "(?, ?, ?, ?, NULLIF(?, ''))");
        }
        result = database_.Run(items_sql, {item_values.begin() + first,
                                           item_values.begin() + last});
      }
      if (result.ok() && !trade_values.empty()) {
        result = database_.Run(trades_sql, trade_values);
      }
      if (result.ok() && !kill_values.empty()) {
        result = database_.Run(kills_sql, kill_values);
      }
      return result.status();
    });
    if (!written.ok()) {
      // Back into the sets for the next flush.
      PutBack().IgnoreError();
      return written;
    }
    // Should this fail, the next flush saves them again, which does no harm.
    if (!trades.empty()) {
      redis_.Pipeline({recorded, {"DEL", kSaving, kItemsSaving}}).IgnoreError();
    } else {
      redis_.Command({"DEL", kSaving, kItemsSaving}).IgnoreError();
    }
    if (!kills.empty()) {
      redis_.Command(counted).IgnoreError();
    }
    saved += rows;
  }
  return saved;
}

absl::StatusOr<int> Players::Unsaved() {
  // A player can be in both sets, and counts once.
  const absl::StatusOr<std::string> counted =
      redis_.Command({"EVAL", kCountUnion, "2", kUnsaved, kSaving});
  if (!counted.ok()) {
    return counted.status();
  }
  int unsaved = 0;
  if (!absl::SimpleAtoi(*counted, &unsaved)) {
    return absl::InternalError("a count of unsaved players that isn't one");
  }
  return unsaved;
}

absl::StatusOr<int> Players::Duplicates() {
  // MySQL takes the serial from the row's state, and indexes it.
  const absl::StatusOr<Result> counted = database_.Run(
      "SELECT COUNT(*) FROM (SELECT serial FROM player_items "
      "WHERE serial IS NOT NULL GROUP BY serial HAVING COUNT(*) > 1) AS twice");
  if (!counted.ok()) {
    return counted.status();
  }
  int duplicates = 0;
  if (counted->rows.empty() ||
      !absl::SimpleAtoi(counted->rows.front().front(), &duplicates)) {
    return absl::InternalError("a count of duplicates that isn't a number");
  }
  return duplicates;
}

absl::StatusOr<std::string> Players::NameOf(const std::string& world,
                                            const std::string& name) {
  const absl::StatusOr<Result> found = database_.Run(
      "SELECT name FROM players WHERE world = ? AND name = ?", {world, name});
  if (!found.ok()) {
    return found.status();
  }
  if (found->rows.empty()) {
    return absl::NotFoundError("nobody is called that");
  }
  return found->rows.front().front();
}

absl::Status Players::Ban(const std::string& world, const std::string& name,
                          bool banned) {
  const absl::StatusOr<Result> found = database_.Run(
      "SELECT account_id FROM players WHERE world = ? AND name = ?",
      {world, name});
  if (!found.ok()) {
    return found.status();
  }
  if (found->rows.empty()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody in $0 is called that.", Name(world)));
  }
  return database_
      .Run("UPDATE accounts SET banned = ? WHERE id = ?",
           {banned ? "1" : "0", found->rows.front().front()})
      .status();
}

absl::Status Players::Report(const std::string& world, uint32_t reporter,
                             const std::string& name,
                             const std::string& reason) {
  const absl::StatusOr<Result> kept = database_.Run(
      "INSERT INTO reports (reporter, reported, reason) "
      "SELECT ?, id, ? FROM players WHERE world = ? AND name = ?",
      {absl::StrCat(reporter), reason, world, name});
  if (!kept.ok()) {
    return kept.status();
  }
  if (kept->affected_rows == 0) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody in $0 is called that.", Name(world)));
  }
  return absl::OkStatus();
}

}  // namespace nanommo
