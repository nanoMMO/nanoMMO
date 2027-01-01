#include "server/storage/players.h"

#include <algorithm>
#include <array>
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
// Subset of kUnsaved whose bag changed too.
constexpr char kItemsUnsaved[] = "items:unsaved";
// Batch in flight to MySQL, kept for a retry until the commit.
constexpr char kSaving[] = "players:saving";
constexpr char kItemsSaving[] = "items:saving";
constexpr char kTrades[] = "trades";
constexpr char kWarKills[] = "war_kills";

std::string Key(const std::string& world, uint32_t id) {
  return absl::StrCat("player:", world, ":", id);
}

// Names the instance that owns the character.
std::string LeaseKey(const std::string& world, uint32_t id) {
  return absl::StrCat("playing:", world, ":", id);
}

// INCR key for lease fencing tokens.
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

// Takes or renews the lease KEYS[1] for instance ARGV[1], for ARGV[2] ms.
// KEYS[2] is the counter for fencing tokens.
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

// Renews the leases KEYS for ARGV[1] ms. Returns the keys that no longer match.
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

// Deletes the lease KEYS[1] if it still equals ARGV[1].
constexpr char kRelease[] = R"lua(
if redis.call('GET', KEYS[1]) == ARGV[1] then
  return redis.call('DEL', KEYS[1])
end
return 0
)lua";

// Transfers the leases KEYS[2..] to instance ARGV[1] for ARGV[2] ms, with new
// fencing tokens from KEYS[1]. Returns the keys transferred.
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

// Moves up to ARGV[1] members from set KEYS[1] to set KEYS[2] and returns them.
constexpr char kTakeBatch[] = R"lua(
local taken = redis.call('SPOP', KEYS[1], ARGV[1])
if #taken > 0 then
  redis.call('SADD', KEYS[2], unpack(taken))
end
return taken
)lua";

// Size of the union of two sets.
constexpr char kCountUnion[] = R"lua(
return #redis.call('SUNION', KEYS[1], KEYS[2])
)lua";

// "bag 0" to "bag 35", or a worn slot such as "main hand".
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

// JSON of the stack's fields other than item and count, or empty.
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

// Continues the trace of the oldest trade and links the others.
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

// What waits in Redis for a flush.
struct Backlog {
  int players = 0;
  int trades = 0;
  int kills = 0;
};

absl::StatusOr<Backlog> CountUnsaved(Redis& redis) {
  const absl::StatusOr<std::vector<std::vector<std::string>>> counts =
      redis.Pipeline(
          {{"SCARD", kUnsaved}, {"XLEN", kTrades}, {"XLEN", kWarKills}});
  Backlog left;
  if (!counts.ok() || !absl::SimpleAtoi(counts->at(0).at(0), &left.players) ||
      !absl::SimpleAtoi(counts->at(1).at(0), &left.trades) ||
      !absl::SimpleAtoi(counts->at(2).at(0), &left.kills)) {
    return absl::UnavailableError("couldn't count the unsaved players");
  }
  return left;
}

// Up to `most` of the `left` entries, which it takes off `left`. They stay in
// the stream until their rows are in MySQL.
absl::StatusOr<std::vector<Redis::Entry>> ReadOldest(Redis& redis,
                                                     const char* stream,
                                                     int most, int& left) {
  if (left <= 0) {
    return std::vector<Redis::Entry>();
  }
  absl::StatusOr<std::vector<Redis::Entry>> oldest =
      redis.Read({"XREAD", "COUNT", absl::StrCat(std::min(left, most)),
                  "STREAMS", stream, "0-0"});
  if (oldest.ok()) {
    left = oldest->empty() ? 0 : left - static_cast<int>(oldest->size());
  }
  return oldest;
}

std::vector<std::string> Deletion(const char* stream,
                                  const std::vector<Redis::Entry>& entries) {
  std::vector<std::string> command = {"XDEL", stream};
  for (const Redis::Entry& entry : entries) {
    command.push_back(entry.id);
  }
  return command;
}

// Moves the players of the trades and up to `left` others from kUnsaved to
// kSaving, and returns their keys.
absl::StatusOr<std::vector<std::string>> TakeKeys(
    Redis& redis, const std::vector<Redis::Entry>& trades, int& left) {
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
        redis.Pipeline(taken);
    if (!moved.ok()) {
      return moved.status();
    }
  }
  // Atomic move, so a player who changes afterwards is marked unsaved again.
  const int room =
      std::min(left, Players::kBatch - static_cast<int>(keys.size()));
  if (room > 0) {
    const absl::StatusOr<std::vector<std::vector<std::string>>> popped =
        redis.Pipeline(
            {{"EVAL", kTakeBatch, "2", kUnsaved, kSaving, absl::StrCat(room)}});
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
  return keys;
}

// A batch of players as values for the placeholders of the statements.
struct PlayerRows {
  int count = 0;
  std::vector<std::string> players;
  std::vector<std::string> skills;
  // Ids of the players whose bag changed, and what is in those bags.
  std::vector<std::string> bags;
  std::vector<std::string> items;
  // Bank moves of the bags that changed.
  struct Deposit {
    uint32_t guild = 0;
    uint64_t id = 0;
    std::string player;
    uint32_t gold = 0;
  };
  std::vector<Deposit> deposits;
  std::vector<std::string> payouts;
};

// The fields of a player's hash, in the order that AddRow() reads them.
constexpr std::array<const char*, 12> kHashFields = {
    "world", "player", "x_mm",   "z_mm",  "experience", "health",
    "land",  "weapon", "skills", "items", "quests",     "faction"};

void AddRow(const std::vector<std::string>& hash, bool bag_changed,
            PlayerRows& rows) {
  // The hash is missing or dates from before characters.
  if (hash[0].empty() || hash[1].empty()) {
    return;
  }
  ++rows.count;
  const std::string& world = hash[0];
  const std::string& player = hash[1];
  rows.players.insert(rows.players.end(), {player, world});
  rows.players.insert(rows.players.end(), hash.begin() + 2, hash.begin() + 8);
  protocol::Inventory bag;
  if (!bag_changed || hash[9].empty() || !bag.ParseFromString(hash[9])) {
    rows.players.insert(rows.players.end(), {"", ""});
  } else {
    rows.players.push_back(absl::StrCat(bag.revision()));
    rows.players.push_back(absl::StrCat(bag.gold()));
    rows.bags.push_back(player);
    const auto add = [&](const protocol::Place& place,
                         const items::Stack& stack) {
      rows.items.insert(rows.items.end(),
                        {player, PlaceName(place), absl::StrCat(stack.item()),
                         absl::StrCat(stack.count()), StateOf(stack)});
    };
    for (const auto& [slot, stack] : bag.bag()) {
      add(InBag(slot), stack);
    }
    for (const auto& [slot, stack] : bag.worn()) {
      add(Worn(static_cast<items::Slot>(slot)), stack);
    }
    for (const protocol::BankMove& move : bag.bank_moves()) {
      if (move.guild() == 0) {
        rows.payouts.push_back(absl::StrCat(move.id()));
      } else {
        rows.deposits.push_back({.guild = move.guild(),
                                 .id = move.id(),
                                 .player = player,
                                 .gold = move.gold()});
      }
    }
  }
  // Hashes from before quests existed keep the value in MySQL.
  protocol::Quests quests;
  std::string json;
  if (!hash[10].empty() && quests.ParseFromString(hash[10])) {
    google::protobuf::util::MessageToJsonString(quests, &json).IgnoreError();
  }
  rows.players.push_back(json);
  rows.players.push_back(hash[11]);
  for (const std::string_view skill :
       absl::StrSplit(hash[8], ',', absl::SkipEmpty())) {
    const std::pair<std::string, std::string> named =
        absl::StrSplit(skill, absl::MaxSplits('=', 1));
    rows.skills.insert(rows.skills.end(), {player, named.first, named.second});
  }
}

absl::StatusOr<PlayerRows> ReadRows(Redis& redis,
                                    const std::vector<std::string>& keys) {
  // Clear the mark before reading the hash, or a change could be lost.
  std::vector<std::vector<std::string>> reads;
  reads.reserve(2 * keys.size());
  for (const std::string& key : keys) {
    reads.push_back({"SMOVE", kItemsUnsaved, kItemsSaving, key});
  }
  for (const std::string& key : keys) {
    std::vector<std::string>& read = reads.emplace_back();
    read = {"HMGET", key};
    read.insert(read.end(), kHashFields.begin(), kHashFields.end());
  }
  const absl::StatusOr<std::vector<std::vector<std::string>>> replies =
      redis.Pipeline(reads);
  if (!replies.ok()) {
    return replies.status();
  }
  PlayerRows rows;
  for (std::size_t i = 0; i < keys.size(); ++i) {
    AddRow((*replies)[keys.size() + i],
           (*replies)[i] == std::vector<std::string>{"1"}, rows);
  }
  return rows;
}

// "row, row, row".
std::string Repeated(std::string_view row, std::size_t count) {
  std::string rows;
  for (std::size_t i = 0; i < count; ++i) {
    absl::StrAppend(&rows, i == 0 ? "" : ", ", row);
  }
  return rows;
}

// UPDATE and not an upsert, so a deleted character stays deleted. Fields
// missing from older hashes are empty and stored as NULL.
absl::Status UpdatePlayers(Database& database, const PlayerRows& rows) {
  constexpr char kRow[] =
      "ROW(?, ?, NULLIF(?, ''), NULLIF(?, ''), ?, NULLIF(?, ''), "
      "COALESCE(NULLIF(?, ''), 'Meadows'), NULLIF(?, ''), NULLIF(?, ''), "
      "NULLIF(?, ''), NULLIF(?, ''), NULLIF(?, ''))";
  return database
      .Run(absl::StrCat(
               "UPDATE players JOIN (VALUES ", Repeated(kRow, rows.count),
               ") AS saved (id, world, x_mm, z_mm, experience, health, land, "
               "weapon, items_revision, gold, quests, faction) "
               "ON players.id = saved.id AND players.world = saved.world "
               "SET players.x_mm = COALESCE(saved.x_mm, players.x_mm), "
               "players.z_mm = COALESCE(saved.z_mm, players.z_mm), "
               "players.experience = saved.experience, "
               "players.health = saved.health, "
               "players.land = saved.land, players.weapon = saved.weapon, "
               "players.items_revision = "
               "COALESCE(saved.items_revision, players.items_revision), "
               "players.gold = COALESCE(saved.gold, players.gold), "
               "players.quests = COALESCE(saved.quests, players.quests), "
               // A faction is permanent, so it's written once.
               "players.faction = COALESCE(players.faction, saved.faction)"),
           rows.players)
      .status();
}

absl::Status WriteItems(Database& database,
                        const std::vector<std::string>& items) {
  // Chunks, since a statement takes up to 65,535 placeholders.
  constexpr std::size_t kRowValues = 5;
  constexpr std::size_t kChunk = Players::kItemRows * kRowValues;
  for (std::size_t first = 0; first < items.size(); first += kChunk) {
    const std::size_t last = std::min(items.size(), first + kChunk);
    const absl::Status written =
        database
            .Run(absl::StrCat("INSERT IGNORE INTO player_items (player, place, "
                              "item, count, state) VALUES ",
                              Repeated("(?, ?, ?, ?, NULLIF(?, ''))",
                                       (last - first) / kRowValues)),
                 {items.begin() + static_cast<std::ptrdiff_t>(first),
                  items.begin() + static_cast<std::ptrdiff_t>(last)})
            .status();
    if (!written.ok()) {
      return written;
    }
  }
  return absl::OkStatus();
}

// Adds the deposits to the banks, once per id. Gold for a guild that has ended
// or whose bank is full goes back as a payout.
absl::Status WriteDeposits(Database& database,
                           std::vector<PlayerRows::Deposit> deposits) {
  // In the order of the guilds, as the transactions of guilds lock them.
  std::ranges::sort(deposits, {}, [](const PlayerRows::Deposit& deposit) {
    return std::pair(deposit.guild, deposit.id);
  });
  for (const PlayerRows::Deposit& deposit : deposits) {
    const std::string guild = absl::StrCat(deposit.guild);
    const std::string gold = absl::StrCat(deposit.gold);
    const absl::StatusOr<Result> noted = database.Run(
        "INSERT IGNORE INTO guild_gold (id, guild, player, gold, settled_at) "
        "VALUES (?, ?, ?, ?, CURRENT_TIMESTAMP(3))",
        {absl::StrCat(deposit.id), guild, deposit.player, gold});
    if (!noted.ok()) {
      return noted.status();
    }
    if (noted->affected_rows == 0) {
      continue;
    }
    const absl::StatusOr<Result> added = database.Run(
        "UPDATE guilds SET gold = gold + CAST(? AS UNSIGNED) "
        "WHERE id = ? AND gold + CAST(? AS UNSIGNED) <= ?",
        {gold, guild, gold, absl::StrCat(Inventory::kMostGold)});
    if (!added.ok()) {
      return added.status();
    }
    if (added->affected_rows > 0) {
      continue;
    }
    const absl::StatusOr<Result> returned = database.Run(
        "INSERT INTO guild_gold (id, guild, player, gold) "
        "VALUES (?, ?, ?, -CAST(? AS SIGNED))",
        {absl::StrCat(NewSerial()), guild, deposit.player, gold});
    if (!returned.ok()) {
      return returned.status();
    }
  }
  return absl::OkStatus();
}

// Together with the gold in the bags. A payout without `settled_at` is handed
// over again.
absl::Status SettlePayouts(Database& database,
                           const std::vector<std::string>& payouts) {
  return database
      .Run(absl::StrCat("UPDATE guild_gold SET settled_at = "
                        "CURRENT_TIMESTAMP(3) WHERE settled_at IS NULL "
                        "AND id IN (",
                        Repeated("?", payouts.size()), ")"),
           payouts)
      .status();
}

absl::Status WritePlayers(Database& database, const PlayerRows& rows) {
  // Guilds before players, as a guild's transactions lock them.
  absl::Status written = WriteDeposits(database, rows.deposits);
  if (written.ok() && !rows.payouts.empty()) {
    written = SettlePayouts(database, rows.payouts);
  }
  if (written.ok() && rows.count > 0) {
    written = UpdatePlayers(database, rows);
  }
  if (written.ok() && !rows.skills.empty()) {
    // IGNORE skips skills already stored, and a rejected row that would block
    // the batch.
    written =
        database
            .Run(absl::StrCat(
                     "INSERT IGNORE INTO player_skills (player, skill, name) "
                     "VALUES ",
                     Repeated("(?, ?, NULLIF(?, ''))", rows.skills.size() / 3)),
                 rows.skills)
            .status();
  }
  if (written.ok() && !rows.bags.empty()) {
    written =
        database
            .Run(absl::StrCat("DELETE FROM player_items WHERE player IN (",
                              Repeated("?", rows.bags.size()), ")"),
                 rows.bags)
            .status();
  }
  if (written.ok()) {
    written = WriteItems(database, rows.items);
  }
  return written;
}

// Unix milliseconds, from an entry's id such as "1766580000000-0".
std::string TimeOf(const Redis::Entry& entry) {
  return entry.id.substr(0, entry.id.find('-'));
}

absl::Status WriteTrades(Database& database,
                         const std::vector<Redis::Entry>& trades) {
  std::vector<std::string> values;
  for (const Redis::Entry& trade : trades) {
    for (const char* field :
         {"id", "world", "player", "player_gave", "partner", "partner_gave"}) {
      values.push_back(FieldOf(trade, field));
    }
    values.push_back(TimeOf(trade));
  }
  // IGNORE skips trades stored by an earlier attempt.
  return database
      .Run(absl::StrCat(
               "INSERT IGNORE INTO trades (id, world, player, player_gave, "
               "partner, partner_gave, traded_at) VALUES ",
               Repeated("(?, ?, ?, ?, ?, ?, FROM_UNIXTIME(? / 1000))",
                        trades.size())),
           values)
      .status();
}

absl::Status WriteWarKills(Database& database,
                           const std::vector<Redis::Entry>& kills) {
  std::vector<std::string> values;
  for (const Redis::Entry& kill : kills) {
    values.push_back(FieldOf(kill, "id"));
    values.push_back(kill.id);
    for (const char* field : {"war", "world", "killer", "victim", "guild"}) {
      values.push_back(FieldOf(kill, field));
    }
    values.push_back(TimeOf(kill));
  }
  // IGNORE skips kills already stored, and kills of a deleted war.
  return database
      .Run(absl::StrCat("INSERT IGNORE INTO war_kills (id, war, world, killer, "
                        "victim, guild, killed_at) VALUES ",
                        Repeated("(COALESCE(NULLIF(?, ''), ?), ?, ?, ?, ?, ?, "
                                 "FROM_UNIXTIME(? / 1000))",
                                 kills.size())),
           values)
      .status();
}

// "3,7,1001=Fire Ring", with the names of designed skills.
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

// Drops fields written by a newer server version.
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

using Row = std::vector<std::string>;

// Of the players table, in the order that Load() selects them.
enum Column : std::size_t {
  kNameColumn,
  kXColumn,
  kZColumn,
  kExperienceColumn,
  kHealthColumn,
  kLandColumn,
  kRevisionColumn,
  kQuestsColumn,
  kGoldColumn,
  kBuildColumn,
  kSkinColumn,
  kHairColorColumn,
  kHairColumn,
  kFactionColumn,
  kEyesColumn,
  kEyeLinesColumn,
  kMouthColumn,
};

constexpr char kSelectPlayer[] =
    "SELECT name, x_mm, z_mm, experience, health, land, items_revision, "
    "quests, gold, build, skin, hair_color, hair, faction, eyes, eye_lines, "
    "mouth FROM players WHERE id = ? AND world = ?";

// What both stores have as text, where Redis has the newer values.
struct SavedText {
  std::string x_mm;
  std::string z_mm;
  std::string experience;
  std::string health;
  std::string land;
  // "3,7=Fire Dance", with the names of those that the player designed.
  std::string skills;
};

// nullopt for characters from before looks, whose columns are NULL.
absl::StatusOr<std::optional<protocol::Looks>> LooksOf(const Row& row) {
  if (row[kBuildColumn].empty()) {
    return std::nullopt;
  }
  bool numbers = true;
  const auto number = [&](Column column) {
    uint32_t value = 0;
    numbers = absl::SimpleAtoi(row[column], &value) && numbers;
    return value;
  };
  protocol::Looks looks;
  looks.set_build(number(kBuildColumn));
  looks.set_skin(number(kSkinColumn));
  looks.set_hair_color(number(kHairColorColumn));
  looks.set_hair(number(kHairColumn));
  // Faces came later.
  if (!row[kEyesColumn].empty() && !row[kEyeLinesColumn].empty() &&
      !row[kMouthColumn].empty()) {
    looks.set_eyes(number(kEyesColumn));
    looks.set_eye_lines(number(kEyeLinesColumn));
    looks.set_mouth(number(kMouthColumn));
  }
  if (!numbers) {
    return absl::InternalError("looks that aren't numbers");
  }
  return looks;
}

absl::StatusOr<protocol::Quests> QuestsIn(const std::string& json) {
  protocol::Quests quests;
  google::protobuf::util::JsonParseOptions options;
  options.ignore_unknown_fields = true;
  if (!json.empty() &&
      !google::protobuf::util::JsonStringToMessage(json, &quests, options)
           .ok()) {
    return absl::InternalError("saved quests that aren't any");
  }
  return quests;
}

void Take(const protocol::Quests& quests, Player& player) {
  player.quests = {quests.on().begin(), quests.on().end()};
  player.quests_done = {quests.done().begin(), quests.done().end()};
  player.flags = {quests.flags().begin(), quests.flags().end()};
  player.professions = {quests.professions().begin(),
                        quests.professions().end()};
  player.quests_revision = quests.revision();
}

absl::Status TakeSkills(std::string_view skills, Player& player) {
  for (const std::string_view skill :
       absl::StrSplit(skills, ',', absl::SkipEmpty())) {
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
  return absl::OkStatus();
}

absl::Status Take(const SavedText& saved, Player& player) {
  int32_t x_mm = 0;
  int32_t z_mm = 0;
  if (!absl::SimpleAtoi(saved.x_mm, &x_mm) ||
      !absl::SimpleAtoi(saved.z_mm, &z_mm) ||
      !absl::SimpleAtoi(saved.experience, &player.experience)) {
    return absl::InternalError("a saved player that isn't numbers");
  }
  player.x = Coordinate::FromMillimetres(x_mm);
  player.z = Coordinate::FromMillimetres(z_mm);
  if (!saved.health.empty() &&
      !absl::SimpleAtoi(saved.health, &player.health)) {
    return absl::InternalError("a saved health that isn't a number");
  }
  player.land = LandNamed(saved.land);
  return TakeSkills(saved.skills, player);
}

}  // namespace

absl::StatusOr<std::string> Players::SkillsOf(uint32_t id) {
  const absl::StatusOr<Result> skills =
      database_.Run("SELECT skill, name FROM player_skills WHERE player = ?",
                    {std::to_string(id)});
  if (!skills.ok()) {
    return skills.status();
  }
  return absl::StrJoin(
      skills->rows, ",", [](std::string* out, const Row& skill) {
        absl::StrAppend(out, skill[0], skill[1].empty() ? "" : "=", skill[1]);
      });
}

absl::StatusOr<Player> Players::Load(const std::string& world, uint32_t id) {
  Span span = StartChildSpan("load player", SpanKind::kInternal);
  // The world keeps out characters that belong to another one.
  const absl::StatusOr<Result> result =
      database_.Run(kSelectPlayer, {std::to_string(id), world});
  if (!result.ok()) {
    return result.status();
  }
  if (result->rows.empty()) {
    return absl::NotFoundError(
        absl::StrCat("no character ", id, " in ", world));
  }
  const Row& row = result->rows.front();
  Player player{.name = row[kNameColumn]};
  // In MySQL alone.
  absl::StatusOr<std::optional<protocol::Looks>> looks = LooksOf(row);
  if (!looks.ok()) {
    return looks.status();
  }
  player.looks = *std::move(looks);
  absl::StatusOr<std::string> skills = SkillsOf(id);
  if (!skills.ok()) {
    return skills.status();
  }
  const absl::StatusOr<Result> items = database_.Run(
      "SELECT place, item, count, state FROM player_items WHERE player = ?",
      {std::to_string(id)});
  if (!items.ok()) {
    return items.status();
  }
  absl::StatusOr<protocol::Inventory> bag =
      BagOf(*items, row[kRevisionColumn], row[kGoldColumn]);
  if (!bag.ok()) {
    return bag.status();
  }
  absl::StatusOr<protocol::Quests> quests = QuestsIn(row[kQuestsColumn]);
  if (!quests.ok()) {
    return quests.status();
  }

  const absl::StatusOr<std::vector<Row>> newer = redis_.Pipeline(
      {{"HMGET", Key(world, id), "x_mm", "z_mm", "experience", "health", "land",
        "skills", "items", "quests", "faction"}});
  if (!newer.ok()) {
    return newer.status();
  }
  const Row& hash = newer->front();
  const SavedText saved = hash[0].empty()
                              ? SavedText{.x_mm = row[kXColumn],
                                          .z_mm = row[kZColumn],
                                          .experience = row[kExperienceColumn],
                                          .health = row[kHealthColumn],
                                          .land = row[kLandColumn],
                                          .skills = *std::move(skills)}
                              : SavedText{.x_mm = hash[0],
                                          .z_mm = hash[1],
                                          .experience = hash[2],
                                          .health = hash[3],
                                          .land = hash[4],
                                          .skills = hash[5]};
  // Hashes from before bags have no items field, and MySQL is up to date then.
  if (!hash[6].empty() && !bag->ParseFromString(hash[6])) {
    return absl::InternalError("a saved bag that isn't one");
  }
  if (!hash[7].empty() && !quests->ParseFromString(hash[7])) {
    return absl::InternalError("saved quests that aren't any");
  }
  // Read from Redis until the saver has written it to MySQL.
  const std::string& faction =
      row[kFactionColumn].empty() ? hash[8] : row[kFactionColumn];
  if (!faction.empty() && !absl::SimpleAtoi(faction, &player.faction)) {
    return absl::InternalError("a saved faction that isn't a number");
  }
  Take(*quests, player);
  player.inventory = Inventory(*std::move(bag));
  if (absl::Status taken = Take(saved, player); !taken.ok()) {
    return taken;
  }
  return player;
}

absl::StatusOr<std::string> PlayerCache::Lease(const std::string& world,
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

bool PlayerCache::Playing(const std::string& world, uint32_t id) {
  return redis_.Command({"GET", LeaseKey(world, id)}).ok();
}

std::set<uint32_t> PlayerCache::Playing(const std::string& world,
                                        const std::vector<uint32_t>& ids) {
  if (ids.empty()) {
    return {};
  }
  std::vector<std::string> get = {"MGET"};
  for (const uint32_t id : ids) {
    get.push_back(LeaseKey(world, id));
  }
  const absl::StatusOr<std::vector<std::vector<std::string>>> leases =
      redis_.Pipeline({get});
  if (!leases.ok() || leases->front().size() != ids.size()) {
    return {};
  }
  std::set<uint32_t> playing;
  for (std::size_t i = 0; i < ids.size(); ++i) {
    if (!leases->front()[i].empty()) {
      playing.insert(ids[i]);
    }
  }
  return playing;
}

absl::StatusOr<std::set<uint32_t>> PlayerCache::Renew(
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

absl::Status PlayerCache::Release(const std::string& world, uint32_t id,
                                  const std::string& lease) {
  return redis_.Command({"EVAL", kRelease, "1", LeaseKey(world, id), lease})
      .status();
}

absl::StatusOr<std::set<uint32_t>> PlayerCache::Pass(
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

absl::StatusOr<std::set<uint32_t>> PlayerCache::Save(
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
  // The saver commits a trade record together with both bags.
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
  // Write only while this instance holds the leases.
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
  // A union, since players may have been marked unsaved again in the meantime.
  return redis_.Transaction(
      {{"SUNIONSTORE", kUnsaved, kUnsaved, kSaving},
       {"DEL", kSaving},
       {"SUNIONSTORE", kItemsUnsaved, kItemsUnsaved, kItemsSaving},
       {"DEL", kItemsSaving}});
}

absl::StatusOr<int> Players::Flush() {
  // Requeue the batch of a failed flush.
  if (const absl::Status back = PutBack(); !back.ok()) {
    return back;
  }
  absl::StatusOr<Backlog> left = CountUnsaved(redis_);
  if (!left.ok()) {
    return left.status();
  }
  int saved = 0;
  while (left->players > 0 || left->trades > 0 || left->kills > 0) {
    const absl::Time read = absl::Now();
    // Trades first, so a record and both bags commit together.
    const absl::StatusOr<std::vector<Redis::Entry>> trades =
        ReadOldest(redis_, kTrades, kBatch / 2, left->trades);
    if (!trades.ok()) {
      return trades.status();
    }
    const absl::StatusOr<std::vector<Redis::Entry>> kills =
        ReadOldest(redis_, kWarKills, kBatch, left->kills);
    if (!kills.ok()) {
      return kills.status();
    }
    const Span saving = StartSavingTrades(*trades, read);
    const absl::StatusOr<std::vector<std::string>> keys =
        TakeKeys(redis_, *trades, left->players);
    if (!keys.ok()) {
      return keys.status();
    }
    if (keys->empty() && kills->empty()) {
      break;
    }
    const absl::StatusOr<PlayerRows> rows = ReadRows(redis_, *keys);
    if (!rows.ok()) {
      return rows.status();
    }
    if (rows->count == 0 && trades->empty() && kills->empty()) {
      redis_.Command({"DEL", kSaving, kItemsSaving}).IgnoreError();
      continue;
    }
    // One transaction, or a failure after the DELETE would leave an empty bag.
    const absl::Status written = database_.Transaction([&] {
      absl::Status written = WritePlayers(database_, *rows);
      if (written.ok() && !trades->empty()) {
        written = WriteTrades(database_, *trades);
      }
      if (written.ok() && !kills->empty()) {
        written = WriteWarKills(database_, *kills);
      }
      return written;
    });
    if (!written.ok()) {
      // Requeue the batch for the next flush.
      PutBack().IgnoreError();
      return written;
    }
    // If this fails, the next flush writes the same rows again.
    if (!trades->empty()) {
      redis_
          .Pipeline(
              {Deletion(kTrades, *trades), {"DEL", kSaving, kItemsSaving}})
          .IgnoreError();
    } else {
      redis_.Command({"DEL", kSaving, kItemsSaving}).IgnoreError();
    }
    if (!kills->empty()) {
      redis_.Command(Deletion(kWarKills, *kills)).IgnoreError();
    }
    saved += rows->count;
  }
  return saved;
}

absl::StatusOr<int> Players::Unsaved() {
  // The union, since a player can be in both sets.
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
  // serial is an indexed generated column over the state JSON.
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

absl::StatusOr<CharacterName> Players::Named(const std::string& world,
                                             const std::string& name) {
  const absl::StatusOr<Result> found =
      database_.Run("SELECT id, name FROM players WHERE world = ? AND name = ?",
                    {world, name});
  if (!found.ok()) {
    return found.status();
  }
  if (found->rows.empty()) {
    return absl::NotFoundError("nobody is called that");
  }
  const std::vector<std::string>& row = found->rows.front();
  CharacterName named{.name = row[1]};
  if (!absl::SimpleAtoi(row[0], &named.id)) {
    return absl::InternalError("a character's id that isn't a number");
  }
  return named;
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
