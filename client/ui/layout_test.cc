#include "client/ui/layout.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/platform/device.h"
#include "client/platform/touch.h"
#include "client/ui/looks/fight.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"

namespace {
constexpr float kPhoneScale = 0.75f;

struct Phone {
  std::string name;
  Vector2 size;
  nanommo::SafeArea safe;
};
const std::vector<Phone> kPhones = {
    {.name = "iPhone SE", .size = {667.0f, 375.0f}},
    {.name = "iPhone 16",
     .size = {852.0f, 393.0f},
     .safe = {.left = 59.0f, .right = 59.0f, .bottom = 21.0f}},
    {.name = "Medium Phone", .size = {914.0f, 411.0f}},
    {.name = "iPhone 16 Plus",
     .size = {932.0f, 430.0f},
     .safe = {.left = 59.0f, .right = 59.0f, .bottom = 21.0f}},
};

std::vector<std::pair<std::string, nanommo::Box>> Pieces(
    const nanommo::Layout& layout, bool battle) {
  std::vector<std::pair<std::string, nanommo::Box>> pieces = {
      {"you", layout.player_frame},
      {"the chat's button", layout.chat_button},
      {"the buttons", layout.buttons},
      {"the target's frame", layout.target_frame},
      {"a boss's bar", layout.boss_bar},
      {"the minimap", layout.minimap},
  };
  if (layout.compass_shown) {
    pieces.emplace_back("the compass", layout.compass);
  }
  if (battle) {
    pieces.emplace_back("the board", layout.board);
  }
  const std::vector<nanommo::Circle> buttons = layout.controls.Buttons();
  for (std::size_t i = 0; i < buttons.size(); ++i) {
    const nanommo::Circle& disc = buttons[i];
    pieces.emplace_back(
        "touch control " + std::to_string(i),
        nanommo::Box{
            .min = {disc.centre.x - disc.radius, disc.centre.y - disc.radius},
            .max = {disc.centre.x + disc.radius, disc.centre.y + disc.radius}});
  }
  return pieces;
}

bool Overlap(const nanommo::Box& a, const nanommo::Box& b) {
  return a.min.x < b.max.x && b.min.x < a.max.x && a.min.y < b.max.y &&
         b.min.y < a.max.y;
}

}  // namespace

TEST(Layout, OnAPhoneNoTwoPiecesOverlapAndEachIsInsideTheSafeArea) {
  for (const Phone& phone : kPhones) {
    for (const bool battle : {false, true}) {
      for (const bool mapped : {true, false}) {
        const nanommo::Layout layout = nanommo::LayOut(
            phone.size, phone.safe, true, kPhoneScale, battle, mapped);
        auto pieces = Pieces(layout, battle);
        if (!mapped) {
          std::erase_if(pieces, [](const auto& piece) {
            return piece.first == "the minimap";
          });
        }
        pieces.emplace_back(
            "the announcements",
            nanommo::Box{layout.announcements,
                         Vector2Add(layout.announcements,
                                    {phone.size.x * 0.25f,
                                     std::min(150.0f * kPhoneScale,
                                              phone.size.y * 0.3f)})});
        pieces.emplace_back("the party",
                            nanommo::Box{layout.party, layout.party});
        pieces.emplace_back("the quests",
                            nanommo::Box{layout.quests, layout.quests});
        const std::string where = phone.name + (battle ? ", in a battle" : "") +
                                  (mapped ? "" : ", without a map");
        for (std::size_t i = 0; i < pieces.size(); ++i) {
          const auto& [name, box] = pieces[i];
          EXPECT_GE(box.min.x, phone.safe.left) << where << ", " << name;
          EXPECT_GE(box.min.y, phone.safe.top) << where << ", " << name;
          EXPECT_LE(box.max.x, phone.size.x - phone.safe.right)
              << where << ", " << name;
          EXPECT_LE(box.max.y, phone.size.y - phone.safe.bottom)
              << where << ", " << name;
          for (std::size_t j = i + 1; j < pieces.size(); ++j) {
            if (name.starts_with("touch") &&
                pieces[j].first.starts_with("touch")) {
              continue;
            }
            EXPECT_FALSE(Overlap(box, pieces[j].second))
                << where << ", " << name << " and " << pieces[j].first;
          }
        }
      }
    }
  }
}

TEST(Layout, TheMapTakesTheCompasssPlace) {
  for (const bool touch : {true, false}) {
    const auto laid = [&](bool mapped) {
      return nanommo::LayOut(kPhones[1].size, kPhones[1].safe, touch,
                             kPhoneScale, false, mapped);
    };
    EXPECT_FALSE(laid(true).compass_shown);
    EXPECT_TRUE(laid(false).compass_shown);
  }
}

TEST(Layout, OnAPhoneEachTouchControlIsAtLeast44PointsAcross) {
  for (const Phone& phone : kPhones) {
    const nanommo::Layout layout =
        nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, false);
    for (const nanommo::Circle& disc : layout.controls.Buttons()) {
      EXPECT_GE(2.0f * disc.radius, 44.0f) << phone.name;
    }
    EXPECT_FLOAT_EQ(layout.controls.stick.min.x, phone.safe.left);
    EXPECT_FLOAT_EQ(layout.controls.stick.max.x - layout.controls.stick.min.x,
                    (phone.size.x - phone.safe.left - phone.safe.right) * 0.4f);
  }
}

TEST(Layout, InCampusMartiusAPhonesBoardTakesTheCompasssPlace) {
  const Phone& phone = kPhones[1];
  const nanommo::Layout field =
      nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, false, false);
  const nanommo::Layout battle =
      nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, true, false);
  EXPECT_TRUE(field.compass_shown);
  EXPECT_FALSE(battle.compass_shown);
  EXPECT_FLOAT_EQ(battle.board.min.y, field.compass.min.y);
  EXPECT_GT(battle.target_frame.min.y, field.target_frame.min.y);
}

TEST(Layout, ABossHasARowUnderTheTargetsAsWideAsIt) {
  for (const bool mapped : {false, true}) {
    const nanommo::Layout layout =
        nanommo::LayOut({1920.0f, 1080.0f}, {}, false, 1.0f, false, mapped);
    EXPECT_FLOAT_EQ(layout.boss_bar.min.x, layout.target_frame.min.x);
    EXPECT_FLOAT_EQ(layout.boss_bar.max.x, layout.target_frame.max.x);
    EXPECT_FLOAT_EQ(layout.boss_bar.min.y,
                    layout.target_frame.min.y + nanommo::looks::kTargetRow);
  }
}

TEST(Layout, APhonesBoardTakesTheRoomOfAHiddenMinimap) {
  const Phone& phone = kPhones[1];
  const nanommo::Layout shown =
      nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, true);
  const nanommo::Layout hidden =
      nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, true, false);
  EXPECT_GT(hidden.board.max.x, shown.board.max.x);
  EXPECT_LE(shown.board.max.x, shown.minimap.min.x);
}

TEST(Layout, OnAComputerNoTwoPiecesOverlapFrom720pToAnUltrawide) {
  struct Desktop {
    Vector2 size;
    float player;
  };
  const std::vector<Desktop> desktops = {
      {{1280.0f, 720.0f}, 1.0f},   {{1920.0f, 1080.0f}, 1.0f},
      {{1920.0f, 1080.0f}, 1.25f}, {{1920.0f, 1200.0f}, 1.5f},
      {{2560.0f, 1440.0f}, 1.0f},  {{3440.0f, 1440.0f}, 1.25f},
      {{3840.0f, 2160.0f}, 1.25f}};
  for (const Desktop& desktop : desktops) {
    for (const bool battle : {false, true}) {
      const float scale =
          nanommo::InterfaceScale(desktop.size.y, desktop.player, 1.0f);
      const nanommo::Layout layout =
          nanommo::LayOut(desktop.size, {}, false, scale, battle, !battle);
      const float half = 358.0f * scale;
      std::vector<std::pair<std::string, nanommo::Box>> pieces = {
          {"the hotbar",
           {{layout.hotbar.x - half, layout.hotbar.y - 150.0f * scale},
            {layout.hotbar.x + half, layout.hotbar.y}}},
          {"the target", layout.target_frame},
          {battle ? "the compass" : "the minimap",
           battle ? layout.compass : layout.minimap},
          {"the chat", layout.chat},
          {"the events", layout.events},
          {"the party",
           {layout.party,
            {layout.party.x + 214.0f * scale,
             desktop.size.y - 300.0f * scale}}}};
      if (desktop.player <= 1.0f) {
        pieces.push_back(
            {"the announcements",
             {layout.announcements, {560.0f * scale, 300.0f * scale}}});
      }
      if (battle) {
        pieces.emplace_back("the board", layout.board);
      }
      for (std::size_t i = 0; i < pieces.size(); ++i) {
        const auto& [name, box] = pieces[i];
        EXPECT_GE(box.min.x, 0.0f) << name << " at " << desktop.size.x;
        EXPECT_LE(box.max.x, desktop.size.x)
            << name << " at " << desktop.size.x;
        EXPECT_LE(box.max.y, desktop.size.y)
            << name << " at " << desktop.size.x;
        for (std::size_t j = i + 1; j < pieces.size(); ++j) {
          EXPECT_FALSE(Overlap(box, pieces[j].second))
              << name << " and " << pieces[j].first << " at " << desktop.size.x
              << (battle ? ", in Campus Martius" : "");
        }
      }
    }
  }
}

TEST(Layout, OnAComputerTheMinimapEndsWhereTheEventsDo) {
  for (const Vector2 size : {Vector2{1280.0f, 720.0f}, {1920.0f, 1080.0f}}) {
    const nanommo::Layout layout =
        nanommo::LayOut(size, {}, false, size.y / 1080.0f, false);
    EXPECT_FLOAT_EQ(layout.minimap.max.x, layout.events.max.x);
    EXPECT_LT(layout.minimap.max.x, size.x);
  }
}

TEST(Layout, OnAComputerABoardIsInTheCornerAndAnnouncementsUnderIt) {
  const Vector2 size{1920.0f, 1080.0f};
  const nanommo::Layout alone = nanommo::LayOut(size, {}, false, 1.0f, false);
  const nanommo::Layout board = nanommo::LayOut(size, {}, false, 1.0f, true);
  EXPECT_LT(board.board.max.x, size.x / 3.0f);
  EXPECT_LT(board.board.max.y, size.y / 6.0f);
  EXPECT_FLOAT_EQ(alone.announcements.y, 0.0f);
  EXPECT_GE(board.announcements.y, board.board.max.y);
}

TEST(Layout, TellsAPhoneHeldUprightApart) {
  EXPECT_TRUE(
      nanommo::LayOut({393.0f, 852.0f}, {}, true, kPhoneScale, false).portrait);
  EXPECT_FALSE(
      nanommo::LayOut({852.0f, 393.0f}, {}, true, kPhoneScale, false).portrait);
  EXPECT_FALSE(
      nanommo::LayOut({720.0f, 1280.0f}, {}, false, 1.0f, false).portrait);
}

TEST(Layout, InAndroidsPixelsEachPieceIsWhereItIsInPoints) {
  constexpr float kPixels = 2.625f;
  const Vector2 size{2400.0f, 1080.0f};
  const nanommo::SafeArea safe{.left = 128.0f, .bottom = 63.0f};
  for (const bool battle : {false, true}) {
    const auto pixels =
        Pieces(nanommo::LayOut(size, safe, true,
                               nanommo::InterfaceScale(size.y, 1.0f, kPixels),
                               battle, true, kPixels),
               battle);
    const auto points = Pieces(
        nanommo::LayOut(
            {size.x / kPixels, size.y / kPixels},
            {.left = safe.left / kPixels, .bottom = safe.bottom / kPixels},
            true, kPhoneScale, battle),
        battle);
    ASSERT_EQ(pixels.size(), points.size());
    for (std::size_t i = 0; i < pixels.size(); ++i) {
      const auto& [name, box] = pixels[i];
      const nanommo::Box& point = points[i].second;
      EXPECT_NEAR(box.min.x, point.min.x * kPixels, 0.01f) << name;
      EXPECT_NEAR(box.min.y, point.min.y * kPixels, 0.01f) << name;
      EXPECT_NEAR(box.max.x, point.max.x * kPixels, 0.01f) << name;
      EXPECT_NEAR(box.max.y, point.max.y * kPixels, 0.01f) << name;
      EXPECT_GE(box.min.x, safe.left) << name;
      EXPECT_LE(box.max.y, size.y - safe.bottom) << name;
    }
  }
}

TEST(Layout, OnAComputerThePiecesGrowWithTheScreen) {
  const nanommo::Layout small =
      nanommo::LayOut({1920.0f, 1080.0f}, {}, false, 1.0f, false);
  const nanommo::Layout large =
      nanommo::LayOut({3840.0f, 2160.0f}, {}, false, 2.0f, false);
  for (const auto& [one, other] :
       {std::pair{small.chat, large.chat},
        std::pair{small.events, large.events},
        std::pair{small.minimap, large.minimap},
        std::pair{small.target_frame, large.target_frame},
        std::pair{small.boss_bar, large.boss_bar}}) {
    EXPECT_FLOAT_EQ(one.min.x * 2.0f, other.min.x);
    EXPECT_FLOAT_EQ(one.min.y * 2.0f, other.min.y);
    EXPECT_FLOAT_EQ(one.max.x * 2.0f, other.max.x);
    EXPECT_FLOAT_EQ(one.max.y * 2.0f, other.max.y);
  }
  EXPECT_FLOAT_EQ(small.hotbar.y * 2.0f, large.hotbar.y);
}
