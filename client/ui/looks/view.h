#ifndef NANOMMO_CLIENT_UI_LOOKS_VIEW_H_
#define NANOMMO_CLIENT_UI_LOOKS_VIEW_H_

#include <functional>
#include <string>
#include <vector>

#include <imgui.h>

#include "client/ui/looks/hand.h"

namespace nanommo::looks {

struct Type {
  ImFont* text = nullptr;
  ImFont* bold = nullptr;
  ImFont* title = nullptr;
  /// For a page of reading.
  ImFont* read = nullptr;
};

struct Person {
  std::string name;
  int level = 1;
  int health = 0;
  int most = 1;
  /// Their cloak's color.
  ImU32 cloth = IM_COL32_WHITE;

  float share() const {
    return static_cast<float>(health) / static_cast<float>(most);
  }
};

struct Target {
  Person who;
  std::string icon;
  int phase = 0;
  /// The blow it's winding up, with the share of the wait that's gone.
  std::string cast;
  float wound = 0.0f;
  float seconds = 0.0f;
};

struct SkillSlot {
  std::string icon;
  std::string key;
  std::string name;
  std::string line;
  /// From 1, just used, to 0.
  float cooling = 0.0f;
  float seconds = 0.0f;
};

struct Said {
  enum class How { kNear, kGuild, kWhisper, kParty, kServer };
  std::string who;
  std::string text;
  How how = How::kNear;
};

struct Event {
  std::string icon;
  std::string text;
  ImU32 tint = IM_COL32_WHITE;
};

struct Plate {
  enum class Kind { kYou, kAlly, kPlayer, kFoe, kTarget };
  Kind kind = Kind::kPlayer;
  std::string name;
  std::string guild;
  /// Over their head, on the screen, and how far off in meters.
  ImVec2 at;
  float away = 0.0f;
  float health = 1.0f;
};

/// A plate as it's drawn, by name or by a mark alone.
struct ShownPlate {
  const Plate* plate = nullptr;
  bool named = false;
};

/// Names your party, then the nearest that have room. The rest get a mark.
std::vector<ShownPlate> Settle(const std::vector<Plate>& plates, ImFont* font,
                               float size, const std::vector<ImVec4>& taken);

/// The biggest guild among them, such as "31 of PleaseSubscribe here".
std::string CrowdLine(const std::vector<Plate>& plates);

struct Hit {
  ImVec2 at;
  std::string text;
  bool yours = true;
  bool heavy = false;
};

/// The land round the player, in meters.
struct Ground {
  struct House {
    float x = 0.0f;
    float z = 0.0f;
    bool tower = false;
  };
  struct Spot {
    float x = 0.0f;
    float z = 0.0f;
    /// "you", "ally", "player", "foe", "target", or an icon's name.
    std::string what;
  };
  float x = 0.0f;
  float z = 0.0f;
  float around = 45.0f;
  /// In radians, clockwise from north.
  float heading = 0.0f;
  std::string name;
  std::function<float(float x, float z)> height;
  std::vector<ImVec2> trees;
  std::vector<House> houses;
  std::vector<ImVec2> wall;
  std::vector<Spot> spots;
};

struct Stack {
  std::string icon;
  std::string name;
  int count = 1;
  ImU32 tint = IM_COL32_WHITE;
  std::vector<std::string> lines;
};

struct Quest {
  std::string name;
  std::string giver;
  std::string text;
  std::string wanted;
  int done = 0;
  int of = 1;
  int experience = 0;
  std::vector<Stack> prizes;
};

struct MenuEntry {
  std::string icon;
  std::string key;
  std::string name;
  bool open = false;
};

/// Where the thumbs go on a touch screen, in pixels.
struct Thumbs {
  struct Disc {
    ImVec2 centre;
    float radius = 0.0f;
  };
  Disc attack;
  Disc page;
  std::vector<Disc> skills;
  Disc stick;
  /// How far the thumb has pushed the stick, of 1 either way.
  ImVec2 pushed;
};

/// All that a look draws, by whatever fills it in.
struct View {
  ImVec2 screen;
  bool touch = false;
  Thumbs thumbs;
  /// What the screen's rounded sides take, on a phone.
  float notch = 0.0f;
  Person you;
  float experience = 0.0f;
  std::vector<Person> party;
  Target target;
  std::vector<SkillSlot> skills;
  std::vector<Said> chat;
  std::vector<Event> events;
  std::vector<Plate> plates;
  std::vector<Hit> hits;
  Ground ground;
  std::vector<Quest> quests;
  std::vector<Stack> bag;
  std::vector<Stack> worn;
  int places = 25;
  int gold = 0;
  /// The place in the bag under the pointer, or -1.
  int pointed = -1;
  std::vector<MenuEntry> menu;
};

/// The sea level's line through a square of ground, as short pieces.
struct Shore {
  std::vector<std::pair<ImVec2, ImVec2>> lines;
  /// Convex pieces of the water, in the same places.
  std::vector<Path> water;
};
Shore ShoreOf(const Ground& ground, ImVec2 min, ImVec2 max, int cells);

/// Where a place in the land falls on a square of the screen.
ImVec2 OnMap(const Ground& ground, ImVec2 min, ImVec2 max, float x, float z);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_VIEW_H_
