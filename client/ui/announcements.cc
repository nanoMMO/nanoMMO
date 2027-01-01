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
#include "absl/strings/str_cat.h"

#include "client/render/glsl.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kTitleSize = 62.0f;
constexpr float kUnderSize = 36.0f;
constexpr ImVec2 kInset{52.0f, 46.0f};
// Fraction of its size that a line shrinks to before it wraps.
constexpr float kLeastShare = 0.7f;
constexpr float kLeastWide = 760.0f;
constexpr float kTall = 320.0f;

constexpr std::array<float, 3> kSmoke{0.086f, 0.067f, 0.059f};
constexpr std::array<float, 3> kChalk{0.95f, 0.91f, 0.83f};
constexpr std::array<float, 3> kGoldChalk{1.0f, 0.77f, 0.36f};

struct Pass {
  Shader shader;
  int wash_place;
  float wash;
};

struct Line {
  float size;
  /// 0 for a line that fits.
  float wrap;
  ImVec2 extent;
};

Line Fitted(const std::string& text, float size, float room) {
  ImFont* font = GetFonts().title;
  const float wide = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str()).x;
  const float share = room / std::max(wide, 1.0f);
  const float fitted = size * std::clamp(share, kLeastShare, 1.0f);
  const float wrap = share < kLeastShare ? room : 0.0f;
  return {.size = fitted,
          .wrap = wrap,
          .extent = font->CalcTextSizeA(fitted, FLT_MAX, wrap, text.c_str())};
}

void Write(ImDrawList* draw, const Line& line, ImVec2 at, ImU32 ink,
           const std::string& text) {
  draw->AddText(GetFonts().title, line.size, at, ink, text.c_str(), nullptr,
                line.wrap);
}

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

std::string Announcements::Words() const {
  if (showing().empty()) {
    return "";
  }
  const Notice& notice = notices_.front();
  return notice.under.empty() ? notice.title
                              : absl::StrCat(notice.title, ", ", notice.under);
}

void Announcements::Clear() { notices_.clear(); }

void Announcements::Set(const char* name, const void* value, int type) {
  const auto [place, added] = places_.try_emplace(name, -1);
  if (added) {
    place->second = GetShaderLocation(shader_, name);
  }
  SetShaderValue(shader_, place->second, value, type);
}

void Announcements::Draw(const Box& place) {
  if (showing().empty()) {
    return;
  }
  if (shader_.id == 0) {
    shader_ = LoadGlslFiles(nullptr, "chalk.frag");
  }
  const Notice& notice = notices_.front();
  const double since = now_ - notice.since.value_or(now_);
  const double going = notice.goes ? (now_ - *notice.goes) / kGoes : 0.0;

  const ImVec2 corner{place.min.x, place.min.y};
  const ImVec2 inset = Ui(kInset);
  const float across = place.max.x - place.min.x - inset.x;
  const Line title = Fitted(notice.title, Ui(kTitleSize), across);
  const Line under = Fitted(notice.under, Ui(kUnderSize), across);
  const float wide = std::max(title.extent.x, under.extent.x);
  // Lines that wrap move the foot of the smoke down.
  const float more =
      title.extent.y - title.size + std::max(0.0f, under.extent.y - under.size);
  const ImVec2 room{std::max(Ui(kLeastWide), 1.9f * (inset.x + wide)),
                    Ui(kTall) + more};

  // ImGui works in points, gl_FragCoord in pixels.
  const float pixels = static_cast<float>(GetRenderWidth()) /
                       std::max(1.0f, ImGui::GetIO().DisplaySize.x);
  const float point = Ui(1.0f);
  const std::array<float, 3> from{
      corner.x * pixels,
      static_cast<float>(GetRenderHeight()) - corner.y * pixels,
      point * pixels};
  const std::array<float, 2> reach{room.x / point, room.y / point};
  const auto seconds = static_cast<float>(since);
  const std::array<float, 2> mist{Eased(since / kComes), Eased(going)};
  const auto drawn = static_cast<float>((since - 0.35) * kHand);
  Set("corner", from.data(), SHADER_UNIFORM_VEC3);
  Set("room", reach.data(), SHADER_UNIFORM_VEC2);
  Set("seconds", &seconds, SHADER_UNIFORM_FLOAT);
  Set("mist", mist.data(), SHADER_UNIFORM_VEC2);
  Set("drawn", &drawn, SHADER_UNIFORM_FLOAT);
  const std::array<float, 2> beside{corner.x > 0.0f ? 1.0f : 0.0f,
                                    corner.y > 0.0f ? 1.0f : 0.0f};
  Set("beside", beside.data(), SHADER_UNIFORM_VEC2);
  Set("smoke", kSmoke.data(), SHADER_UNIFORM_VEC3);
  Set("chalk", kChalk.data(), SHADER_UNIFORM_VEC3);

  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  Pass pass{.shader = shader_,
            .wash_place = GetShaderLocation(shader_, "wash"),
            .wash = 1.0f};
  draw->AddCallback(Begin, &pass, sizeof(pass));
  draw->AddRectFilled(corner, {corner.x + room.x, corner.y + room.y},
                      IM_COL32_WHITE);
  draw->AddCallback(End);

  pass.wash = 0.0f;
  draw->AddCallback(Begin, &pass, sizeof(pass));
  const ImVec2 at{corner.x + inset.x, corner.y + inset.y};
  const bool reached = notice.tone == Tone::kReached;
  const ImU32 ink = Of(reached ? kGoldChalk : kChalk, 1.0f);
  // Second pass with a jittered offset at 7 Hz, for a hand-drawn look.
  const int redraw = static_cast<int>(since * 7.0);
  const float slip = Ui(1.1f);
  const ImVec2 off{slip * std::sin(static_cast<float>(redraw) * 2.4f),
                   slip * std::cos(static_cast<float>(redraw) * 1.7f)};
  Write(draw, title, at, ink, notice.title);
  Write(draw, title, {at.x + off.x, at.y + off.y},
        Of(reached ? kGoldChalk : kChalk, 0.4f), notice.title);
  const float rule = at.y + title.extent.y + title.size * 0.12f;
  Ruled(draw, {at.x - Ui(6.0f), rule},
        std::min(title.extent.x + Ui(38.0f), across + Ui(6.0f)),
        Of(reached ? kChalk : kGoldChalk, 0.95f), redraw);
  if (!notice.under.empty()) {
    Write(draw, under, {at.x + Ui(2.0f), rule + Ui(12.0f)}, Of(kChalk, 0.95f),
          notice.under);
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
  // Revision 0 means the quests haven't arrived.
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

bool WarNews::Started(const protocol::GuildWar& war) {
  if (war.enemy() == enemy_) {
    return false;
  }
  enemy_ = war.enemy();
  return !enemy_.empty();
}

bool WarNews::Decided(const protocol::Guild& guild) {
  const int64_t ended = guild.last_war().ended();
  if (guild.name() != guild_) {
    guild_ = guild.name();
    ended_ = ended;
    return false;
  }
  if (ended <= ended_) {
    return false;
  }
  ended_ = ended;
  return true;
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
