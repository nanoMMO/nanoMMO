#include "client/ui/settings.h"

#include <raylib.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#include "absl/strings/str_cat.h"
#include "google/protobuf/text_format.h"

#include "client/platform/files.h"
#include "client/render/style.h"
#include "client/settings.pb.h"
#include "common/content/text.h"

#ifdef __ANDROID__
#include "client/ports/android/activity.h"
#endif

namespace nanommo {

#ifndef __ANDROID__
namespace {

std::string Environment(const char* name, const std::string& otherwise) {
  const char* value = std::getenv(name);
  return value != nullptr && *value != '\0' ? value : otherwise;
}

}  // namespace
#endif

std::string SettingsPath() {
#if defined(__ANDROID__)
  // Android apps have no home directory.
  return android::DataFolder() + "/settings.txtpb";
#elif defined(__APPLE__)
  return Environment("HOME", ".") +
         "/Library/Application Support/nanoMMO/settings.txtpb";
#elif defined(_WIN32)
  return Environment("APPDATA", ".") + "/nanoMMO/settings.txtpb";
#else
  return Environment("XDG_CONFIG_HOME", Environment("HOME", ".") + "/.config") +
         "/nanommo/settings.txtpb";
#endif
}

absl::StatusOr<Settings> LoadSettings(const std::string& path) {
  Settings loaded;
  if (!Readable(path)) {
    return loaded;
  }
  const absl::StatusOr<std::string> text = ReadFile(path);
  if (!text.ok()) {
    return text.status();
  }
  settings::Settings file;
  const absl::Status parsed = ParseText(*text, file);
  if (!parsed.ok()) {
    return absl::InvalidArgumentError(
        absl::StrCat(path, ", ", parsed.message()));
  }
  // std::clamp passes NaN through.
  const settings::Sound& sound = file.sound();
  if (sound.has_master() && !std::isnan(sound.master())) {
    loaded.sound.master = std::clamp(sound.master(), 0.0f, 1.0f);
  }
  if (sound.has_music() && !std::isnan(sound.music())) {
    loaded.sound.music = std::clamp(sound.music(), 0.0f, 1.0f);
  }
  if (sound.has_effects() && !std::isnan(sound.effects())) {
    loaded.sound.effects = std::clamp(sound.effects(), 0.0f, 1.0f);
  }
  if (sound.has_muted()) {
    loaded.sound.muted = sound.muted();
  }
  const settings::Graphics& graphics = file.graphics();
  if (graphics.has_bloom()) {
    loaded.graphics.bloom = graphics.bloom();
  }
  if (graphics.has_antialias()) {
    loaded.graphics.antialias = graphics.antialias();
  }
  if (graphics.has_day_night()) {
    loaded.graphics.day_night = graphics.day_night();
  }
  if (graphics.has_weather()) {
    loaded.graphics.weather = graphics.weather();
  }
  if (graphics.has_shadows()) {
    loaded.graphics.shadows = graphics.shadows();
  }
  if (graphics.has_light_shafts()) {
    loaded.graphics.light_shafts = graphics.light_shafts();
  }
  if (graphics.has_soft_light()) {
    loaded.graphics.soft_light = graphics.soft_light();
  }
  if (graphics.has_reflections()) {
    loaded.graphics.reflections = graphics.reflections();
  }
  if (graphics.has_grass() && settings::Grass_IsValid(graphics.grass())) {
    loaded.graphics.grass = static_cast<GrassDetail>(graphics.grass());
  }
  if (graphics.has_style()) {
    loaded.graphics.style = StyleOf(graphics.style());
  }
  if (graphics.has_poses() && settings::Poses_IsValid(graphics.poses())) {
    loaded.graphics.poses = static_cast<Poses>(graphics.poses());
  }
  if (graphics.has_heavy_blows() && !std::isnan(graphics.heavy_blows())) {
    loaded.graphics.heavy_blows =
        std::clamp(graphics.heavy_blows(), 0.0f, 1.0f);
  }
  const settings::Interface& ui = file.ui();
  if (ui.has_scale() && !std::isnan(ui.scale())) {
    loaded.ui.scale = std::clamp(ui.scale(), 0.5f, 2.0f);
  }
  if (ui.has_minimap()) {
    loaded.ui.minimap = ui.minimap();
  }
  if (ui.has_minimap_turns()) {
    loaded.ui.minimap_turns = ui.minimap_turns();
  }
  if (ui.has_events()) {
    loaded.ui.events = ui.events();
  }
  if (ui.has_bubbles()) {
    loaded.ui.bubbles = ui.bubbles();
  }
  // Points. Guards against a corrupt file.
  constexpr float kWidest = 4000.0f;
  if (ui.has_chat_width() && std::isfinite(ui.chat_width())) {
    loaded.ui.chat_width = std::clamp(ui.chat_width(), 0.0f, kWidest);
  }
  if (ui.has_chat_height() && std::isfinite(ui.chat_height())) {
    loaded.ui.chat_height = std::clamp(ui.chat_height(), 0.0f, kWidest);
  }
  if (ui.has_chat_times()) {
    loaded.ui.chat_times = ui.chat_times();
  }
  loaded.ui.hotbar = {ui.slots().begin(), ui.slots().end()};
  if (loaded.ui.hotbar.empty()) {
    loaded.ui.hotbar_of_nine = {ui.hotbar().begin(), ui.hotbar().end()};
  }
  if (ui.has_language()) {
    loaded.ui.language = ui.language();
  }
  const settings::Nameplates& plates = ui.nameplates();
  NameplateSettings& shown = loaded.ui.nameplates;
  shown.monsters = plates.has_monsters() ? plates.monsters() : shown.monsters;
  shown.players = plates.has_players() ? plates.players() : shown.players;
  shown.npcs = plates.has_npcs() ? plates.npcs() : shown.npcs;
  shown.yours = plates.has_yours() ? plates.yours() : shown.yours;
  shown.health = plates.has_health() ? plates.health() : shown.health;
  shown.levels = plates.has_levels() ? plates.levels() : shown.levels;
  shown.guilds = plates.has_guilds() ? plates.guilds() : shown.guilds;
  if (file.servers().has_last()) {
    loaded.servers.last = file.servers().last();
  }
  loaded.servers.username = file.servers().username();
  loaded.servers.world = file.servers().world();
  loaded.servers.character = file.servers().character();
  return loaded;
}

absl::Status SaveSettings(const std::string& path, const Settings& player) {
  settings::Settings file;
  file.mutable_sound()->set_master(player.sound.master);
  file.mutable_sound()->set_music(player.sound.music);
  file.mutable_sound()->set_effects(player.sound.effects);
  file.mutable_sound()->set_muted(player.sound.muted);
  file.mutable_graphics()->set_bloom(player.graphics.bloom);
  file.mutable_graphics()->set_antialias(player.graphics.antialias);
  file.mutable_graphics()->set_day_night(player.graphics.day_night);
  file.mutable_graphics()->set_weather(player.graphics.weather);
  file.mutable_graphics()->set_shadows(player.graphics.shadows);
  file.mutable_graphics()->set_light_shafts(player.graphics.light_shafts);
  file.mutable_graphics()->set_soft_light(player.graphics.soft_light);
  file.mutable_graphics()->set_reflections(player.graphics.reflections);
  file.mutable_graphics()->set_grass(
      static_cast<settings::Grass>(player.graphics.grass));
  file.mutable_graphics()->set_poses(
      static_cast<settings::Poses>(player.graphics.poses));
  file.mutable_graphics()->set_heavy_blows(player.graphics.heavy_blows);
  file.mutable_graphics()->set_style(StyleAt(player.graphics.style).key);
  file.mutable_ui()->set_scale(player.ui.scale);
  file.mutable_ui()->set_minimap(player.ui.minimap);
  file.mutable_ui()->set_minimap_turns(player.ui.minimap_turns);
  file.mutable_ui()->set_events(player.ui.events);
  file.mutable_ui()->set_bubbles(player.ui.bubbles);
  file.mutable_ui()->set_chat_width(player.ui.chat_width);
  file.mutable_ui()->set_chat_height(player.ui.chat_height);
  file.mutable_ui()->set_chat_times(player.ui.chat_times);
  for (const uint32_t skill : player.ui.hotbar) {
    file.mutable_ui()->add_slots(skill);
  }
  for (const uint32_t skill : player.ui.hotbar_of_nine) {
    file.mutable_ui()->add_hotbar(skill);
  }
  file.mutable_ui()->set_language(player.ui.language);
  const NameplateSettings& shown = player.ui.nameplates;
  settings::Nameplates& plates = *file.mutable_ui()->mutable_nameplates();
  plates.set_monsters(shown.monsters);
  plates.set_players(shown.players);
  plates.set_npcs(shown.npcs);
  plates.set_yours(shown.yours);
  plates.set_health(shown.health);
  plates.set_levels(shown.levels);
  plates.set_guilds(shown.guilds);
  if (!player.servers.last.empty()) {
    file.mutable_servers()->set_last(player.servers.last);
  }
  if (!player.servers.username.empty()) {
    file.mutable_servers()->set_username(player.servers.username);
  }
  if (!player.servers.world.empty()) {
    file.mutable_servers()->set_world(player.servers.world);
    file.mutable_servers()->set_character(player.servers.character);
  }
  std::string text;
  if (!google::protobuf::TextFormat::PrintToString(file, &text)) {
    return absl::InternalError("couldn't print the settings");
  }

  MakeDirectory(GetDirectoryPath(path.c_str()));
  const std::string written = path + ".new";
  {
    std::ofstream out(written, std::ios::binary | std::ios::trunc);
    out << text;
    if (!out.flush()) {
      return absl::UnavailableError(absl::StrCat("couldn't write ", written));
    }
  }
  // std::rename doesn't replace an existing file on Windows.
#if defined(_WIN32)
  if (!MoveFileExA(written.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
    return absl::UnavailableError(absl::StrCat(
        "couldn't replace ", path, ": Windows error ", GetLastError()));
  }
#else
  if (std::rename(written.c_str(), path.c_str()) != 0) {
    return absl::UnavailableError(
        absl::StrCat("couldn't replace ", path, ": ", std::strerror(errno)));
  }
#endif
  return absl::OkStatus();
}

}  // namespace nanommo
