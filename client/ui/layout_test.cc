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
  for (const nanommo::UiLook look :
       {nanommo::UiLook::kWineAndGold, nanommo::UiLook::kWoodcut}) {
    for (const Phone& phone : kPhones) {
      for (const bool battle : {false, true}) {
        for (const bool mapped : {true, false}) {
          const nanommo::Layout layout = nanommo::LayOut(
              phone.size, phone.safe, true, kPhoneScale, battle, mapped, look);
          auto pieces = Pieces(layout, battle);
          if (!mapped) {
            std::erase_if(pieces, [](const auto& piece) {
              return piece.first == "the minimap";
            });
          }
          const std::string where =
              phone.name + (battle ? ", in a battle" : "") +
              (mapped ? "" : ", without a map") +
              (look == nanommo::UiLook::kWoodcut ? ", in the woodcut" : "");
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
}

TEST(Layout, OnAPhoneTheWoodcutsMapTakesTheCompasssPlace) {
  const Phone& phone = kPhones[1];
  const auto laid = [&](bool mapped) {
    return nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, false,
                           mapped, nanommo::UiLook::kWoodcut);
  };
  EXPECT_FALSE(laid(true).compass_shown);
  EXPECT_TRUE(laid(false).compass_shown);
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
      nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, false);
  const nanommo::Layout battle =
      nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, true);
  EXPECT_TRUE(field.compass_shown);
  EXPECT_FALSE(battle.compass_shown);
  EXPECT_FLOAT_EQ(battle.board.min.y, field.compass.min.y);
  EXPECT_GT(battle.target_frame.min.y, field.target_frame.min.y);
  EXPECT_TRUE(
      nanommo::LayOut({1280.0f, 720.0f}, {}, false, 0.75f, true).compass_shown);
}

TEST(Layout, APhonesBoardTakesTheRoomOfAHiddenMinimap) {
  const Phone& phone = kPhones[1];
  const nanommo::Layout shown =
      nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, true);
  const nanommo::Layout hidden =
      nanommo::LayOut(phone.size, phone.safe, true, kPhoneScale, true, false);
  EXPECT_GT(hidden.board.max.x, shown.minimap.min.x);
  EXPECT_LE(shown.board.max.x, shown.minimap.min.x);
}

TEST(Layout, InTheWoodcutNoTwoPiecesOverlapFrom720pToAnUltrawide) {
  struct Desktop {
    Vector2 size;
    float player;
  };
  const std::vector<Desktop> desktops = {
      {{1280.0f, 720.0f}, 1.0f},   {{1920.0f, 1080.0f}, 1.0f},
      {{1920.0f, 1080.0f}, 1.25f}, {{1920.0f, 1200.0f}, 1.6f},
      {{2560.0f, 1440.0f}, 1.0f},  {{3440.0f, 1440.0f}, 1.25f},
      {{3840.0f, 2160.0f}, 1.25f}};
  for (const Desktop& desktop : desktops) {
    for (const bool battle : {false, true}) {
      const float scale =
          nanommo::InterfaceScale(desktop.size.y, desktop.player, 1.0f);
      const nanommo::Layout layout =
          nanommo::LayOut(desktop.size, {}, false, scale, battle, true,
                          nanommo::UiLook::kWoodcut);
      const float half = 372.0f * scale;
      std::vector<std::pair<std::string, nanommo::Box>> pieces = {
          {"the hotbar",
           {{layout.hotbar.x - half, layout.hotbar.y - 150.0f * scale},
            {layout.hotbar.x + half, layout.hotbar.y}}},
          {"the buttons", layout.buttons},
          {"the target", layout.target_frame},
          {"the minimap", layout.minimap},
          {"the chat", layout.chat},
          {"the events", layout.events},
          {"the compass", layout.compass}};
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
    nanommo::SetPixelsPerPoint(kPixels);
    const auto pixels = Pieces(
        nanommo::LayOut(size, safe, true,
                        nanommo::InterfaceScale(size.y, 1.0f, kPixels), battle),
        battle);
    nanommo::SetPixelsPerPoint(1.0f);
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

TEST(Layout, OnAComputerEachPieceIsWhereItWas) {
  for (const auto& [size, s] : {std::pair{Vector2{1280.0f, 720.0f}, 0.75f},
                                std::pair{Vector2{3840.0f, 2160.0f}, 2.0f}}) {
    const float w = size.x;
    const float h = size.y;
    const nanommo::Layout layout = nanommo::LayOut(size, {}, false, s, false);
    EXPECT_FALSE(layout.touch);
    EXPECT_FLOAT_EQ(layout.player_frame.min.x, 18 * s);
    EXPECT_FLOAT_EQ(layout.player_frame.min.y, 18 * s);
    const float compass = std::min(620 * s, w * 0.6f);
    EXPECT_FLOAT_EQ(layout.compass.min.x, (w - compass) / 2);
    EXPECT_FLOAT_EQ(layout.compass.min.y, 14 * s);
    EXPECT_FLOAT_EQ(layout.compass.max.x - layout.compass.min.x, compass);
    EXPECT_FLOAT_EQ(layout.compass.max.y - layout.compass.min.y, 48 * s);
    const float radius = 26 * s;
    const float width = radius + 250 * s;
    EXPECT_FLOAT_EQ(layout.target_frame.min.x, (w - width) / 2 - 6 * s);
    EXPECT_FLOAT_EQ(layout.target_frame.min.y,
                    70 * s + 33 * s - 33 * s + 6 * s - 4 * s);
    EXPECT_FLOAT_EQ(layout.board.min.x, (w - 3 * 150 * s) / 2);
    EXPECT_FLOAT_EQ(layout.board.min.y, 146 * s);
    EXPECT_FLOAT_EQ(layout.boss_bar.min.x, (w - 520 * s) / 2);
    EXPECT_FLOAT_EQ(layout.boss_bar.min.y, 146 * s);
    EXPECT_FLOAT_EQ(layout.minimap_radius, 100);
    EXPECT_FLOAT_EQ(layout.minimap.max.x, w - 18 * s);
    EXPECT_FLOAT_EQ(layout.minimap.min.y, 18 * s);
    EXPECT_FLOAT_EQ(layout.minimap.max.x - layout.minimap.min.x,
                    2 * (100 * s + 7 * s) + 8 * s);
    EXPECT_FLOAT_EQ(layout.hotbar.x, w / 2);
    EXPECT_FLOAT_EQ(layout.hotbar.y, h - 14 * s);
    EXPECT_FLOAT_EQ(layout.chat.min.x, 18 * s);
    EXPECT_FLOAT_EQ(layout.chat.max.y, h - 18 * s);
    EXPECT_FLOAT_EQ(layout.chat.max.x - layout.chat.min.x, 440 * s);
    EXPECT_FLOAT_EQ(layout.chat.max.y - layout.chat.min.y, 240 * s);
    EXPECT_FLOAT_EQ(layout.chat_button.min.x, 18 * s - 4 * s);
    EXPECT_FLOAT_EQ(layout.chat_button.max.y, h - 18 * s + 4 * s);
    EXPECT_FLOAT_EQ(layout.buttons.max.x, w - 18 * s + 4 * s);
    EXPECT_FLOAT_EQ(layout.buttons.max.y, h - 18 * s + 4 * s);
  }
}
