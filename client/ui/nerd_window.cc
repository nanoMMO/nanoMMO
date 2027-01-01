#include "client/ui/nerd_window.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

#include <imgui.h>
#include <raymath.h>
#include "absl/strings/str_format.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/ui/formulas.h"
#include "client/ui/theme.h"
#include "common/protocol/positions.h"

namespace nanommo {

namespace {

constexpr float kWidth = 390.0f;
constexpr float kValues = 250.0f;
constexpr float kFormulas = 135.0f;
constexpr float kGraphHeight = 54.0f;
// Milliseconds at the top of the graph.
constexpr float kSlowest = 40.0f;
constexpr ImU32 kPlayerPlace = IM_COL32(110, 220, 255, 230);
constexpr ImU32 kMonsterPlace = IM_COL32(255, 170, 90, 230);

std::string Thousands(int64_t number) {
  std::string digits = std::to_string(number);
  for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3) {
    digits.insert(static_cast<std::size_t>(at), ",");
  }
  return digits;
}

void Row(const char* label, const std::string& value) {
  ImGui::PushStyleColor(ImGuiCol_Text, colors::kMuted);
  ImGui::TextUnformatted(label);
  ImGui::PopStyleColor();
  ImGui::SameLine(Ui(kValues));
  ImGui::TextUnformatted(value.c_str());
}

void Formula(const char* label, const std::string& text) {
  ImGui::PushStyleColor(ImGuiCol_Text, colors::kMuted);
  ImGui::TextUnformatted(label);
  ImGui::PopStyleColor();
  ImGui::SameLine(Ui(kFormulas));
  ImGui::PushTextWrapPos(Ui(kWidth));
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopTextWrapPos();
}

std::string Milliseconds(float milliseconds) {
  return absl::Substitute(Tr("$0 ms"), absl::StrFormat("%.1f", milliseconds));
}

std::string KilobytesASecond(float bytes) {
  return absl::Substitute(Tr("$0 kB a second"),
                          absl::StrFormat("%.1f", bytes / 1000.0f));
}

void DrawGraph(const std::array<float, NerdWindow::kGraph>& graph, int next) {
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 size = Ui({kWidth, kGraphHeight});
  const ImVec2 max{min.x + size.x, min.y + size.y};
  ImDrawList* draw = ImGui::GetWindowDrawList();
  DrawWell(draw, min, max, 0.0f);
  const auto height = [&](float milliseconds) {
    return max.y - Ui(3.0f) -
           (size.y - Ui(6.0f)) * std::min(milliseconds / kSlowest, 1.0f);
  };
  for (const float line : {1000.0f / 60.0f, 1000.0f / 30.0f}) {
    draw->AddLine({min.x + Ui(3.0f), height(line)},
                  {max.x - Ui(3.0f), height(line)},
                  Faded(colors::kFaint, 0.45f));
  }
  std::array<ImVec2, NerdWindow::kGraph> points;
  for (int i = 0; i < NerdWindow::kGraph; ++i) {
    const float across =
        static_cast<float>(i) / static_cast<float>(NerdWindow::kGraph - 1);
    points[i] = {min.x + Ui(3.0f) + (size.x - Ui(6.0f)) * across,
                 height(graph[(next + i) % NerdWindow::kGraph])};
  }
  draw->AddPolyline(points.data(), NerdWindow::kGraph, colors::kGood, 0,
                    Ui(1.5f));
  ImGui::Dummy(size);
}

bool Behind(const Camera3D& camera, Vector3 at) {
  return Vector3DotProduct(Vector3Subtract(at, camera.position),
                           Vector3Subtract(camera.target, camera.position)) <=
         0.0f;
}

void DrawPlace(ImDrawList* draw, const Terrain& terrain, const Camera3D& camera,
               Position place, const Figure* drawn, ImU32 color) {
  // Meters.
  constexpr float kRing = 0.4f;
  constexpr float kOver = 0.05f;
  constexpr float kFarthest = 90.0f;
  constexpr int kSides = 16;
  const float x = place.x.metres();
  const float z = place.z.metres();
  const Vector3 middle{x, terrain.Height(x, z) + kOver, z};
  if (Behind(camera, middle) ||
      Vector3Distance(middle, camera.position) > kFarthest) {
    return;
  }
  std::array<ImVec2, kSides> ring;
  for (int i = 0; i < kSides; ++i) {
    const float angle = 2.0f * std::numbers::pi_v<float> * i / kSides;
    const Vector2 at = GetWorldToScreen(
        {x + kRing * std::cos(angle), middle.y, z + kRing * std::sin(angle)},
        camera);
    ring[i] = {at.x, at.y};
  }
  draw->AddPolyline(ring.data(), kSides, color, ImDrawFlags_Closed, Ui(1.5f));
  if (drawn == nullptr) {
    return;
  }
  const Vector3 shown{
      drawn->position.x,
      terrain.Height(drawn->position.x, drawn->position.z) + kOver,
      drawn->position.z};
  if (Behind(camera, shown)) {
    return;
  }
  const Vector2 from = GetWorldToScreen(middle, camera);
  const Vector2 to = GetWorldToScreen(shown, camera);
  draw->AddLine({from.x, from.y}, {to.x, to.y}, color, Ui(1.5f));
  draw->AddCircleFilled({to.x, to.y}, Ui(2.5f), color);
}

}  // namespace

void NerdWindow::Toggle(const Drawing& drawing) {
  open_ = !open_;
  if (open_) {
    look_ = WireLook::kOver;
    parts_ = {};
    drawing_ = drawing;
    server_places_ = false;
  }
}

std::string Listed(const NerdNumbers& numbers, const NerdFrame& frame) {
  return absl::StrFormat(
      "round_trip %.1f\nreceived %.0f\nsent %.0f\nupdates %.1f\n",
      frame.round_trip, numbers.received, numbers.sent, numbers.updates);
}

bool NerdWindow::Add(const NerdFrame& frame, double now) {
  last_ = frame;
  const float took = 1000.0f * frame.took;
  graph_[next_] = took;
  next_ = (next_ + 1) % kGraph;
  if (!since_) {
    since_ = now;
    before_ = frame.traffic;
    update_seen_ = frame.sent;
    return false;
  }
  ++frames_;
  took_ += took;
  worst_ = std::max(worst_, took);
  logic_ += 1000.0f * frame.logic;
  world_ += 1000.0f * frame.world;
  interface_ += 1000.0f * frame.interface;
  if (frame.sent != update_seen_) {
    update_seen_ = frame.sent;
    ++updates_;
  }
  const double over = now - *since_;
  if (over < kEvery) {
    return false;
  }
  const auto count = static_cast<float>(frames_);
  const auto seconds = static_cast<float>(over);
  const auto received =
      static_cast<float>(frame.traffic.bytes_in - before_.bytes_in);
  numbers_ = {
      .frames = count / seconds,
      .frame = took_ / count,
      .worst = worst_,
      .logic = logic_ / count,
      .world = world_ / count,
      .interface = interface_ / count,
      .updates = static_cast<float>(updates_) / seconds,
      .received = received / seconds,
      .sent = static_cast<float>(frame.traffic.bytes_out - before_.bytes_out) /
              seconds,
      .update = updates_ > 0 ? received / static_cast<float>(updates_) : 0.0f,
  };
  since_ = now;
  before_ = frame.traffic;
  frames_ = 0;
  took_ = 0.0f;
  worst_ = 0.0f;
  logic_ = 0.0f;
  world_ = 0.0f;
  interface_ = 0.0f;
  updates_ = 0;
  return true;
}

Drawing NerdWindow::Applied(const Drawing& drawing) const {
  if (!open_) {
    return drawing;
  }
  Drawing applied = drawing_;
  applied.grass = drawing.grass;
  applied.sight = drawing.sight;
  applied.resolution = drawing.resolution;
  return applied;
}

void NerdWindow::Build(const combat::Combat& rules) {
  if (!open_) {
    return;
  }
  ImGui::SetNextWindowPos(Ui({16.0f, 16.0f}), ImGuiCond_FirstUseEver);
  if (!BeginPanel(
          TrLabel("Stats for nerds"), &open_,
          ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
              ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing)) {
    EndPanel();
    return;
  }
  const NerdNumbers& n = numbers_;
  DrawGraph(graph_, next_);
  Row(Tr("Frames a second"), absl::StrFormat("%.0f", n.frames));
  Row(Tr("A frame takes"), absl::Substitute(Tr("$0 ms, $1 at worst"),
                                            absl::StrFormat("%.1f", n.frame),
                                            absl::StrFormat("%.1f", n.worst)));
  Row(Tr("The game's own work"), Milliseconds(n.logic));
  Row(Tr("Drawing the world"), Milliseconds(n.world));
  Row(Tr("Drawing the interface"), Milliseconds(n.interface));
  ImGui::TextDisabled(
      "%s", Tr("Those three are time on the CPU, before the GPU's part."));

  ImGui::SeparatorText(Tr("What's drawn"));
  const bool counted = last_.drawn.draws > 0;
  Row(Tr("Draw calls"),
      Thousands(counted ? last_.drawn.draws : last_.work.draws));
  Row(Tr("For shadows, for reflections"),
      absl::Substitute("$0, $1",
                       Thousands(counted ? last_.work.shadows.draws
                                         : last_.work.shadow_draws),
                       Thousands(counted ? last_.work.mirror.draws
                                         : last_.work.reflected_draws)));
  Row(Tr("Triangles"),
      Thousands(counted ? last_.drawn.triangles : last_.work.triangles));
  Row(Tr("Characters"), Thousands(last_.figures));
  Row(Tr("Pixels"),
      absl::Substitute(Tr("$0 by $1"), last_.width, last_.height));

  ImGui::SeparatorText(Tr("The network"));
  if (last_.online) {
    Row(Tr("To the server and back"), Milliseconds(last_.round_trip));
    Row(Tr("Everyone else is drawn"),
        absl::Substitute(
            Tr("$0 ms ago"),
            absl::StrFormat("%.0f", static_cast<double>(last_.behind))));
    if (last_.wait) {
      Row(Tr("Third longest wait"), WorkOutDelay(*last_.wait));
    }
    Row(Tr("Updates a second"), absl::StrFormat("%.0f", n.updates));
    Row(Tr("Received"), KilobytesASecond(n.received));
    Row(Tr("An update"),
        absl::Substitute(Tr("$0 bytes"), Thousands(std::lround(n.update))));
    Row(Tr("Sent"), KilobytesASecond(n.sent));
    Row(Tr("Players, monsters"),
        absl::Substitute("$0, $1", last_.players, last_.monsters));
    Row(Tr("Held back for the budget"), Thousands(last_.held));
    Row(Tr("Inputs without an answer"), Thousands(last_.waiting));
    Row(Tr("The worlds come over"), last_.traffic.udp ? "UDP" : "TCP");
    ImGui::Checkbox(TrLabel("Where the server has everyone"), &server_places_);
  } else {
    ImGui::TextDisabled("%s",
                        Tr("This world runs in the client, without a server."));
  }

  if (blow_) {
    const WorkedBlow worked = WorkOut(rules, *blow_);
    ImGui::SeparatorText(Tr("Your last blow"));
    Formula(Tr("Chance to miss"), worked.miss);
    Formula(Tr("Critical hit"), worked.critical);
    Formula(Tr("Damage"), worked.damage);
    Formula(Tr("On average"), worked.average);
  }

  ImGui::SeparatorText(Tr("Show the world as"));
  int look = static_cast<int>(look_);
  ImGui::RadioButton(TrLabel("Its picture"), &look,
                     static_cast<int>(WireLook::kPicture));
  ImGui::RadioButton(TrLabel("Its picture with the wires"), &look,
                     static_cast<int>(WireLook::kOver));
  ImGui::RadioButton(TrLabel("The wires alone"), &look,
                     static_cast<int>(WireLook::kAlone));
  look_ = static_cast<WireLook>(look);

  ImGui::SeparatorText(Tr("Draw"));
  const float second = Ui(kWidth / 3.0f);
  const float third = Ui(2.0f * kWidth / 3.0f);
  ImGui::Checkbox(TrLabel("Sky"), &parts_.sky);
  ImGui::SameLine(second);
  ImGui::Checkbox(TrLabel("Land"), &parts_.land);
  ImGui::SameLine(third);
  ImGui::Checkbox(TrLabel("Grass"), &parts_.grass);
  ImGui::Checkbox(TrLabel("Water"), &parts_.water);
  ImGui::SameLine(second);
  ImGui::Checkbox(TrLabel("Props"), &parts_.props);
  ImGui::SameLine(third);
  ImGui::Checkbox(TrLabel("Characters"), &parts_.figures);
  ImGui::Checkbox(TrLabel("Cloaks"), &parts_.cloaks);
  ImGui::SameLine(second);
  ImGui::Checkbox(TrLabel("Effects"), &parts_.effects);
  ImGui::SameLine(third);
  ImGui::Checkbox(TrLabel("Weather"), &parts_.weather);

  ImGui::SeparatorText(Tr("With"));
  ImGui::Checkbox(TrLabel("Fog"), &parts_.fog);
  ImGui::SameLine(second);
  ImGui::Checkbox(TrLabel("Shadows"), &drawing_.shadows);
  ImGui::SameLine(third);
  ImGui::Checkbox(TrLabel("Reflections"), &drawing_.reflections);
  ImGui::Checkbox(TrLabel("Soft light"), &drawing_.soft_light);
  ImGui::SameLine(second);
  ImGui::Checkbox(TrLabel("Bloom"), &drawing_.bloom);
  ImGui::SameLine(third);
  ImGui::Checkbox(TrLabel("Light shafts"), &drawing_.light_shafts);
  ImGui::Checkbox(TrLabel("Anti-aliasing"), &drawing_.antialias);
  // No fading, to keep the numbers readable while playing.
  EndPanel(false);
}

void DrawServerPlaces(const protocol::World& newest,
                      const std::vector<Figure>& figures,
                      const Terrain& terrain, const Camera3D& camera) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const auto drawn = [&figures](uint32_t id, bool monster) -> const Figure* {
    const auto found = std::ranges::find_if(figures, [&](const Figure& figure) {
      return figure.id == id && figure.monster == monster && !figure.npc;
    });
    return found != figures.end() ? &*found : nullptr;
  };
  for (const protocol::Player& player : newest.players()) {
    DrawPlace(draw, terrain, camera, PositionOf(player),
              drawn(player.id(), false), kPlayerPlace);
  }
  for (const protocol::Monster& monster : newest.monsters()) {
    DrawPlace(draw, terrain, camera, PositionOf(monster),
              drawn(monster.id(), true), kMonsterPlace);
  }
}

}  // namespace nanommo
