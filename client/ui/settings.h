#ifndef NANOMMO_CLIENT_UI_SETTINGS_H_
#define NANOMMO_CLIENT_UI_SETTINGS_H_

#include <cstdint>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "client/render/graphics.h"
#include "client/sound/sound.h"
#include "client/ui/looks/look.h"

namespace nanommo {

struct NameplateSettings {
  /// These show always, the others while they're pointed at or picked.
  bool monsters = false;
  bool players = false;
  bool npcs = false;
  bool yours = false;
  bool health = true;
  bool levels = true;
  bool guilds = true;

  bool operator==(const NameplateSettings&) const = default;
};

struct InterfaceSettings {
  /// From half to twice.
  float scale = 1.0f;
  UiLook look = UiLook::kWineAndGold;
  bool minimap = true;
  bool minimap_turns = false;
  bool events = true;
  bool bubbles = true;
  /// In points at a scale of one, or 0 for the least its place has.
  float chat_width = 0.0f;
  float chat_height = 0.0f;
  bool chat_times = false;
  /// The skills after the swing, by id, or empty for the order of their levels.
  std::vector<uint32_t> hotbar;
  NameplateSettings nameplates;
  /// A code of kLanguages in translations.h, or empty for English.
  std::string language;

  bool operator==(const InterfaceSettings&) const = default;
};

struct ServerSettings {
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

std::string SettingsPath();

/// The defaults for what the file doesn't have, or without a file.
absl::StatusOr<Settings> LoadSettings(const std::string& path);

/// Renames it into place, which leaves the old file whole after a crash.
absl::Status SaveSettings(const std::string& path, const Settings& player);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SETTINGS_H_
