#include "client/ui/announcements.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include <rlgl.h>

#include "client/render/glsl.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In points at the interface's scale.
constexpr float kTitleSize = 62.0f;
constexpr float kUnderSize = 21.0f;
constexpr ImVec2 kInset{52.0f, 46.0f};
constexpr float kLeastWide = 760.0f;
constexpr float kTall = 320.0f;

constexpr std::array<float, 3> kPale{0.93f, 0.91f, 0.88f};
constexpr std::array<float, 3> kGraphite{0.15f, 0.13f, 0.19f};
constexpr std::array<float, 3> kDusk{0.085f, 0.07f, 0.13f};
constexpr std::array<float, 3> kChalk{0.93f, 0.90f, 0.84f};
constexpr std::array<float, 3> kRedChalk{0.62f, 0.20f, 0.09f};
constexpr std::array<float, 3> kGoldChalk{1.0f, 0.77f, 0.36f};

struct Pass {
  Shader shader;
  int wash_place;
  float wash;
};

ImU32 Of(const std::array<float, 3>& color, float alpha) {
  return ImGui::ColorConvertFloat4ToU32({color[0], color[1], color[2], alpha});
}

float Eased(double share) {
  const auto t = static_cast<float>(std::clamp(share, 0.0, 1.0));
  return t * t * (3.0f - 2.0f * t);
}

void Begin(const ImDrawList* /*list*/, const ImDrawCmd* command) {
  const Pass& pass = *static_cast<const Pass*>(command->UserCallbackData);
  BeginShaderMode(pass.shader);
  SetShaderValue(pass.shader, pass.wash_place, &pass.wash,
                 SHADER_UNIFORM_FLOAT);
}

void End(const ImDrawList* /*list*/, const ImDrawCmd* /*command*/) {
  EndShaderMode();
}

// A line as a hand draws one, twice over.
void Ruled(ImDrawList* draw, ImVec2 from, float length, ImU32 color, int seed) {
  for (int time = 0; time < 2; ++time) {
    constexpr int kPoints = 24;
    std::array<ImVec2, kPoints> points;
    for (int k = 0; k < kPoints; ++k) {
      const float share = static_cast<float>(k) / (kPoints - 1);
      const float phase = static_cast<float>(seed * 5 + time * 3) + share * 9;
      points[k] = {from.x + share * length * (time == 0 ? 1.0f : 0.94f),
                   from.y + Ui(1.3f) * std::sin(phase) +
                       Ui(static_cast<float>(time) * 3.2f) - Ui(3.0f) * share};
    }
    draw->AddPolyline(points.data(), kPoints, color,
                      std::max(1.0f, Ui(time == 0 ? 2.2f : 1.4f)));
  }
}

}  // namespace

Announcements::~Announcements() {
  if (shader_.id != 0) {
    UnloadShader(shader_);
  }
}

void Announcements::Announce(std::string title, std::string under, Tone tone) {
  const bool waits = std::ranges::any_of(notices_, [&](const Notice& notice) {
    return notice.title == title && notice.under == under;
  });
  if (!title.empty() && !waits) {
    notices_.push_back(
        {.title = std::move(title), .under = std::move(under), .tone = tone});
  }
}

void Announcements::Update(double now) {
  now_ = now;
  while (!notices_.empty()) {
    Notice& notice = notices_.front();
    if (!notice.since) {
      notice.since = now;
    }
    const double hold = notices_.size() > 1 ? kHoldBusy : kHold;
    if (!notice.goes && now - *notice.since >= kComes + hold) {
      notice.goes = now;
    }
    if (!notice.goes || now - *notice.goes < kGoes) {
      return;
    }
    notices_.pop_front();
  }
}

const std::string& Announcements::showing() const {
  static const std::string none;
  return notices_.empty() || !notices_.front().since ? none
                                                     : notices_.front().title;
}

void Announcements::Clear() { notices_.clear(); }

void Announcements::Set(const char* name, const void* value, int type) {
  const auto [place, added] = places_.try_emplace(name, -1);
  if (added) {
    place->second = GetShaderLocation(shader_, name);
  }
  SetShaderValue(shader_, place->second, value, type);
}

void Announcements::Draw(ImVec2 corner, bool dark) {
  if (showing().empty()) {
    return;
  }
  if (shader_.id == 0) {
    shader_ = LoadGlslFiles(nullptr, "pencil.frag");
  }
  Notice& notice = notices_.front();
  notice.dark = notice.dark.value_or(dark);
  const bool night = *notice.dark;
  const double since = now_ - *notice.since;
  const double going = notice.goes ? (now_ - *notice.goes) / kGoes : 0.0;

  const Fonts& fonts = GetFonts();
  const float size = Ui(kTitleSize);
  const float under_size = Ui(kUnderSize);
  const float wide =
      fonts.title->CalcTextSizeA(size, FLT_MAX, 0.0f, notice.title.c_str()).x;
  const float under_wide =
      fonts.title
          ->CalcTextSizeA(under_size, FLT_MAX, 0.0f, notice.under.c_str())
          .x;
  const ImVec2 inset = Ui(kInset);
  const ImVec2 room{
      std::max(Ui(kLeastWide), 1.9f * (inset.x + std::max(wide, under_wide))),
      Ui(kTall)};

  // Our units are ImGui's, which a dense screen has several pixels for.
  const float pixels = static_cast<float>(GetRenderWidth()) /
                       std::max(1.0f, ImGui::GetIO().DisplaySize.x);
  const float point = Ui(1.0f);
  const std::array<float, 3> from{
      corner.x * pixels,
      static_cast<float>(GetRenderHeight()) - corner.y * pixels,
      point * pixels};
  const std::array<float, 2> across{room.x / point, room.y / point};
  const auto seconds = static_cast<float>(since);
  const std::array<float, 2> mist{Eased(since / kComes), Eased(going)};
  const auto drawn = static_cast<float>((since - 0.35) * kHand);
  const std::array<float, 3>& paper = night ? kDusk : kPale;
  const std::array<float, 3>& lead = night ? kChalk : kGraphite;
  Set("corner", from.data(), SHADER_UNIFORM_VEC3);
  Set("room", across.data(), SHADER_UNIFORM_VEC2);
  Set("seconds", &seconds, SHADER_UNIFORM_FLOAT);
  Set("mist", mist.data(), SHADER_UNIFORM_VEC2);
  Set("drawn", &drawn, SHADER_UNIFORM_FLOAT);
  Set("paper", paper.data(), SHADER_UNIFORM_VEC3);
  Set("lead", lead.data(), SHADER_UNIFORM_VEC3);

  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const int place = GetShaderLocation(shader_, "wash");
  Pass pass{.shader = shader_, .wash_place = place, .wash = 1.0f};
  draw->AddCallback(Begin, &pass, sizeof(pass));
  draw->AddRectFilled(corner, {corner.x + room.x, corner.y + room.y},
                      IM_COL32_WHITE);
  draw->AddCallback(End);

  pass.wash = 0.0f;
  draw->AddCallback(Begin, &pass, sizeof(pass));
  const ImVec2 at{corner.x + inset.x, corner.y + inset.y};
  const bool reached = notice.tone == Tone::kReached;
  const std::array<float, 3>& accent = night ? kGoldChalk : kRedChalk;
  const ImU32 ink = Of(reached ? accent : lead, 1.0f);
  // Gone over a second time, a little off, seven times a second anew.
  const int redraw = static_cast<int>(since * 7.0);
  const float slip = Ui(1.1f);
  const ImVec2 off{slip * std::sin(static_cast<float>(redraw) * 2.4f),
                   slip * std::cos(static_cast<float>(redraw) * 1.7f)};
  draw->AddText(fonts.title, size, at, ink, notice.title.c_str());
  draw->AddText(fonts.title, size, {at.x + off.x, at.y + off.y},
                Of(reached ? accent : lead, 0.4f), notice.title.c_str());
  const float rule = at.y + size * 1.12f;
  Ruled(draw, {at.x - Ui(6.0f), rule}, wide + Ui(38.0f),
        Of(reached ? lead : accent, 0.95f), redraw);
  if (!notice.under.empty()) {
    draw->AddText(fonts.title, under_size, {at.x + Ui(2.0f), rule + Ui(12.0f)},
                  Of(lead, 0.95f), notice.under.c_str());
  }
  draw->AddCallback(End);
}

Milestones::News Milestones::Update(uint32_t character, int level,
                                    const protocol::Quests& quests) {
  News news;
  if (character != character_) {
    character_ = character;
    level_ = level;
    done_.reset();
  } else if (level > level_) {
    news.level = level;
  }
  level_ = level;
  // Before the first one comes, we don't know what they've done.
  if (quests.revision() == 0) {
    return news;
  }
  std::set<uint32_t> done(quests.done().begin(), quests.done().end());
  if (done_) {
    std::ranges::copy_if(
        done, std::back_inserter(news.quests),
        [&](uint32_t quest) { return !done_->contains(quest); });
  }
  done_ = std::move(done);
  return news;
}

bool TownGate::Entered(bool in_town, double now) {
  const bool entered = in_town && !in_ && now - left_ >= kAway;
  if (in_ && !in_town) {
    left_ = now;
  }
  in_ = in_town;
  return entered;
}

void TownGate::Arrive(bool in_town) {
  in_ = in_town;
  left_ = -1e9;
}

}  // namespace nanommo
