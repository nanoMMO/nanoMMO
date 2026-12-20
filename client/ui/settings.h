#ifndef NANOMMO_CLIENT_UI_SETTINGS_H_
#define NANOMMO_CLIENT_UI_SETTINGS_H_

#include <cstdint>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "client/render/graphics.h"
#include "client/sound/sound.h"

namespace nanommo {

/// The names over heads, which show while the pointer's on someone, or they're
/// picked, and always for those the player says, with what the player says.
struct NameplateSettings {
  /// Whose show always.
  bool monsters = false;
  bool players = false;
  bool npcs = false;
  bool yours = false;
  /// What shows with a name: a health bar under it, the level before it, and
  /// a player's guild.
  bool health = true;
  bool levels = true;
  bool guilds = true;

  bool operator==(const NameplateSettings&) const = default;
};

/// How the interface looks, as the player sets it.
struct InterfaceSettings {
  /// How much bigger or smaller than its size for the screen the interface
  /// is drawn, from half to twice.
  float scale = 1.0f;
  /// Whether the minimap's in the top right, and whether it turns with the
  /// camera, so that what's ahead is up, rather than north. The map's on M
  /// either way.
  bool minimap = true;
  bool minimap_turns = false;
  /// Whether the game's events have a window of their own, or are in the
  /// chat.
  bool events = true;
  /// Whether what the players nearby say shows in bubbles over their heads.
  bool bubbles = true;
  /// The chat's size, in points at a scale of one, as the player left it, or
  /// 0 for the least its place has, and whether its lines show when they were
  /// said.
  float chat_width = 0.0f;
  float chat_height = 0.0f;
  bool chat_times = false;
  /// The hotbar's skills after the swing, by their ids, in the order the
  /// player dragged them into: none, for the order of their levels.
  std::vector<uint32_t> hotbar;
  NameplateSettings nameplates;
  /// The language the interface is in, by its code, as translations.h's
  /// kLanguages has it: none for English.
  std::string language;

  bool operator==(const InterfaceSettings&) const = default;
};

/// The servers the client logs in to.
struct ServerSettings {
  /// The address of the last login that succeeded, which the login screen's
  /// Server row starts with, and empty before the first.
  std::string last;

  bool operator==(const ServerSettings&) const = default;
};

/// What the player sets, which the client keeps between runs.
struct Settings {
  SoundSettings sound;
  GraphicsSettings graphics;
  InterfaceSettings ui;
  ServerSettings servers;

  bool operator==(const Settings&) const = default;
};

/// Where the player's settings go, which is Application Support on macOS, the
/// folder Android gives the app, and the XDG config folder elsewhere, which is
/// ~/.config unless set.
std::string SettingsPath();

/// The settings in the file, with the defaults for what it doesn't have. With
/// no file, as on a first run, they're all the defaults.
absl::StatusOr<Settings> LoadSettings(const std::string& path);

/// Writes the settings next to the path, and renames them over it, as a
/// rename replaces a file in one step: a crash halfway through leaves the old
/// file whole.
absl::Status SaveSettings(const std::string& path, const Settings& player);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SETTINGS_H_
