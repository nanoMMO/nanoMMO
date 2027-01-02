// Renders films with the game's renderer, see docs/cinema.md.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_split.h"

#include "client/cinematics/stage.h"
#include "client/figures/characters.h"
#include "client/render/glsl.h"
#include "common/content/content.h"
#include "common/content/film.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "tools/cinema/shoot.h"

namespace {

using nanommo::cinema::Shot;

// Prints up to 12 of the highest places, or places at the shore, for a camera.
int Heights(const std::string& name, bool shore) {
  const absl::StatusOr<nanommo::world::World> world =
      nanommo::ReadWorld(nanommo::ContentFolder());
  if (!world.ok()) {
    std::cerr << "nanommo_cinema: " << world.status().message() << '\n';
    return 1;
  }
  if (!nanommo::IsLand(name)) {
    std::cerr << "nanommo_cinema: no land called " << name << '\n';
    return 2;
  }
  const int land = nanommo::LandNamed(name);
  const nanommo::Terrain terrain = nanommo::cinema::TerrainOf(*world, land);
  struct Place {
    float x, z, height;
  };
  std::vector<Place> places;
  const float edge = terrain.half_size() - 4.0f;
  for (float x = -edge; x <= edge; x += 2.0f) {
    for (float z = -edge; z <= edge; z += 2.0f) {
      const float height = terrain.Height(x, z);
      if (!terrain.Walkable(x, z)) {
        continue;
      }
      // Dry ground with water within 6 m.
      const bool by_sea =
          height > 0.4f && height < 2.5f &&
          std::ranges::any_of(
              std::array<std::pair<float, float>, 4>{
                  {{6.0f, 0.0f}, {-6.0f, 0.0f}, {0.0f, 6.0f}, {0.0f, -6.0f}}},
              [&](const auto& d) {
                return terrain.Height(x + d.first, z + d.second) < -0.3f;
              });
      if (!shore || by_sea) {
        places.push_back({x, z, height});
      }
    }
  }
  std::ranges::sort(places, [](const Place& a, const Place& b) {
    return a.height > b.height;
  });
  std::vector<Place> kept;
  for (const Place& place : places) {
    if (std::ranges::none_of(kept, [&](const Place& k) {
          return std::hypot(k.x - place.x, k.z - place.z) < 25.0f;
        })) {
      kept.push_back(place);
    }
    if (kept.size() == 12) {
      break;
    }
  }
  for (const Place& place : kept) {
    std::cout << name << " x " << place.x << " z " << place.z << " height "
              << place.height << '\n';
  }
  return 0;
}

// Prints the flattest open places for a fight, best first.
int Scout(const std::string& name, float radius) {
  const absl::StatusOr<nanommo::world::World> world =
      nanommo::ReadWorld(nanommo::ContentFolder());
  if (!world.ok()) {
    std::cerr << "nanommo_cinema: " << world.status().message() << '\n';
    return 1;
  }
  if (!nanommo::IsLand(name)) {
    std::cerr << "nanommo_cinema: no land called " << name << '\n';
    return 2;
  }
  const int land = nanommo::LandNamed(name);
  const nanommo::Terrain terrain = nanommo::cinema::TerrainOf(*world, land);
  struct Place {
    float x, z, rise;
  };
  std::vector<Place> places;
  const float edge = terrain.half_size() - radius - 4.0f;
  for (float x = -edge; x <= edge; x += 2.0f) {
    for (float z = -edge; z <= edge; z += 2.0f) {
      float low = 1e9f, high = -1e9f;
      bool open = true;
      for (float dx = -radius; dx <= radius && open; dx += 1.0f) {
        for (float dz = -radius; dz <= radius && open; dz += 1.0f) {
          if (dx * dx + dz * dz > radius * radius) {
            continue;
          }
          open = terrain.Walkable(x + dx, z + dz) &&
                 terrain.Height(x + dx, z + dz) > 0.3f;
          low = std::min(low, terrain.Height(x + dx, z + dz));
          high = std::max(high, terrain.Height(x + dx, z + dz));
        }
      }
      if (open) {
        places.push_back({x, z, high - low});
      }
    }
  }
  std::ranges::sort(places, {}, &Place::rise);
  std::vector<Place> kept;
  for (const Place& place : places) {
    if (std::ranges::none_of(kept, [&](const Place& k) {
          return std::hypot(k.x - place.x, k.z - place.z) < 2.0f * radius;
        })) {
      kept.push_back(place);
    }
    if (kept.size() == 12) {
      break;
    }
  }
  for (const Place& place : kept) {
    std::cout << name << " x " << place.x << " z " << place.z << " rise "
              << place.rise << " height " << terrain.Height(place.x, place.z)
              << '\n';
  }
  return 0;
}

// `name` is a file of shots, or a cinematic of the game, without the lines.
absl::StatusOr<nanommo::cinema::Film> FilmOf(const std::string& name,
                                             const nanommo::Content& content) {
  for (const auto& [id, cinematic] : content.cinematics) {
    if (cinematic.name() == name) {
      nanommo::cinema::Film film;
      *film.mutable_shots() = cinematic.shots();
      return film;
    }
  }
  return nanommo::cinema::ReadFilm(name);
}

int Check(const std::string& name) {
  const auto content = nanommo::ReadContent(nanommo::ContentFolder());
  if (!content.ok()) {
    std::cerr << "nanommo_cinema: " << content.status().message() << '\n';
    return 1;
  }
  const absl::StatusOr<nanommo::cinema::Film> film = FilmOf(name, *content);
  if (!film.ok()) {
    std::cerr << "nanommo_cinema: " << film.status().message() << '\n';
    return 1;
  }
  bool clear = true;
  for (const Shot& shot : film->shots()) {
    const nanommo::Terrain terrain = nanommo::cinema::TerrainOf(
        content->world, nanommo::cinema::LandOf(shot));
    for (const std::string& line :
         nanommo::cinema::Overlaps(shot, *content, terrain)) {
      std::cout << line << '\n';
      clear = false;
    }
  }
  return clear ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 4 && std::string(argv[1]) == "scout") {
    return Scout(argv[2], std::strtof(argv[3], nullptr));
  }
  if (argc == 3 && std::string(argv[1]) == "check") {
    return Check(argv[2]);
  }
  if (argc == 3 &&
      (std::string(argv[1]) == "peaks" || std::string(argv[1]) == "shores")) {
    return Heights(argv[2], std::string(argv[1]) == "shores");
  }
  if (argc < 3) {
    std::cerr << "usage: nanommo_cinema <film> <out dir> [key=value ...]\n"
                 "       nanommo_cinema check <film>\n"
                 "       nanommo_cinema scout <land> <radius>\n"
                 "A film is a file of shots or the name of a cinematic.\n";
    return 2;
  }
  nanommo::cinema::Options options;
  options.out = argv[2];
  std::set<std::string> wanted;
  bool sized = false;
  std::string folder = nanommo::ContentFolder();
  for (int i = 3; i < argc; ++i) {
    const std::vector<std::string> pair = absl::StrSplit(argv[i], '=');
    if (pair.size() != 2) {
      std::cerr << "nanommo_cinema: not key=value: " << argv[i] << '\n';
      return 2;
    }
    const std::string& key = pair[0];
    const std::string& value = pair[1];
    if (key == "shots") {
      for (const auto& id : absl::StrSplit(value, ',')) {
        wanted.emplace(id);
      }
    } else if (key == "size") {
      sized = std::sscanf(value.c_str(), "%dx%d", &options.width,
                          &options.height) == 2;
    } else if (key == "fps") {
      options.fps = std::strtof(value.c_str(), nullptr);
    } else if (key == "tall") {
      options.tall = value == "1";
    } else if (key == "still") {
      options.still = std::strtof(value.c_str(), nullptr);
    } else if (key == "content") {
      folder = value;
    } else if (key == "shaders") {
      nanommo::ReadGlslFrom(value);
    } else {
      std::cerr << "nanommo_cinema: unknown key " << key << '\n';
      return 2;
    }
  }
  if (options.tall && !sized) {
    options.width = 1080;
    options.height = 1920;
  }

  const auto content = nanommo::ReadContent(folder);
  if (!content.ok()) {
    std::cerr << "nanommo_cinema: " << content.status().message() << '\n';
    return 1;
  }
  const absl::StatusOr<nanommo::cinema::Film> film = FilmOf(argv[1], *content);
  if (!film.ok()) {
    std::cerr << "nanommo_cinema: " << film.status().message() << '\n';
    return 1;
  }
  // Hidden window for the GL context. Frames go to render textures.
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(320, 180, "nanoMMO cinema");
  if (!IsWindowReady()) {
    return 1;
  }
  SetTargetFPS(0);
  int failed = 0;
  for (const Shot& shot : film->shots()) {
    if (wanted.empty() || wanted.contains(shot.id())) {
      if (const absl::Status shown =
              nanommo::cinema::Shoot(shot, *content, options);
          !shown.ok()) {
        std::cerr << "nanommo_cinema: " << shown.message() << '\n';
        ++failed;
      }
    }
  }
  CloseWindow();
  return failed == 0 ? 0 : 1;
}
