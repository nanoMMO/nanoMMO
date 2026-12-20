#include "client/platform/text_bar.h"

#include <optional>
#include <string>
#include <utility>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/platform/text_field.h"
#include "client/platform/touch.h"
#include "client/ui/safe_area.h"

namespace {

using nanommo::TextBar;
using Keyboard = nanommo::TextBar::Keyboard;

// The bar's place, the chat's field under it, and points on each and on
// neither.
constexpr nanommo::Box kBar{.min = {12.0f, 12.0f}, .max = {840.0f, 56.0f}};
constexpr ImGuiID kChat = 7;
constexpr Vector2 kOnTheField{150.0f, 310.0f};
constexpr Vector2 kOnTheBar{400.0f, 30.0f};
constexpr Vector2 kElsewhere{600.0f, 200.0f};

// A frame's fields, with the chat's among them, showing the text.
nanommo::TextFields Fields(std::string text = "") {
  nanommo::TextFields fields;
  fields.Show({.id = kChat,
               .box = {.min = {100.0f, 300.0f}, .max = {400.0f, 330.0f}},
               .hint = "Press Enter to chat",
               .text = std::move(text)});
  return fields;
}

// A bar that a finger has opened on the chat's field.
TextBar Open(nanommo::TextFields& fields) {
  TextBar bar;
  bar.Update(fields, kOnTheField, kBar, U"");
  return bar;
}

TEST(TextBar, OpensOnTheFieldAFingerLiftsOffWithItsText) {
  nanommo::TextFields fields = Fields("hello");
  TextBar bar;
  // A finger that lifts elsewhere opens no bar.
  EXPECT_EQ(bar.Update(fields, kElsewhere, kBar, U""), Keyboard::kStay);
  EXPECT_FALSE(bar.open());
  EXPECT_FALSE(fields.editing().has_value());

  EXPECT_EQ(bar.Update(fields, kOnTheField, kBar, U""), Keyboard::kShow);
  EXPECT_TRUE(bar.open());
  EXPECT_EQ(bar.text(), "hello");
  EXPECT_EQ(bar.hint(), "Press Enter to chat");
  EXPECT_FALSE(bar.password());
  EXPECT_EQ(fields.editing(), kChat);
}

TEST(TextBar, TypesIntoItsFieldAndEnterEndsIt) {
  nanommo::TextFields fields = Fields();
  TextBar bar = Open(fields);
  EXPECT_EQ(bar.Update(fields, std::nullopt, kBar, U"hi"), Keyboard::kStay);
  EXPECT_EQ(fields.TakeText(kChat), "hi");
  EXPECT_FALSE(fields.TakeEnter(kChat));

  // Enter sends what's typed, ends the field and puts the keyboard away.
  EXPECT_EQ(bar.Update(fields, std::nullopt, kBar, U"!\n"), Keyboard::kHide);
  EXPECT_EQ(fields.TakeText(kChat), "hi!");
  EXPECT_TRUE(fields.TakeEnter(kChat));
  EXPECT_FALSE(bar.open());
  EXPECT_FALSE(fields.editing().has_value());
}

TEST(TextBar, ABackspaceTakesAWholeCharacterOff) {
  nanommo::TextFields fields = Fields();
  TextBar bar = Open(fields);
  // A ș is two bytes of UTF-8, and a face is four.
  bar.Update(fields, std::nullopt, kBar, U"aș\U0001F600");
  EXPECT_EQ(bar.text(), "a\xC8\x99\xF0\x9F\x98\x80");
  bar.Update(fields, std::nullopt, kBar, U"\b");
  EXPECT_EQ(bar.text(), "a\xC8\x99");
  bar.Update(fields, std::nullopt, kBar, U"\b");
  EXPECT_EQ(fields.TakeText(kChat), "a");
  // And one more than there are leaves it empty.
  bar.Update(fields, std::nullopt, kBar, U"\b\b");
  EXPECT_EQ(fields.TakeText(kChat), "");
  EXPECT_TRUE(bar.open());
}

TEST(TextBar, KeepsWhatsTypedWhenItsFieldIsTappedAgain) {
  // The field shows what was typed a frame late.
  nanommo::TextFields fields = Fields();
  TextBar bar = Open(fields);
  bar.Update(fields, std::nullopt, kBar, U"hi");
  EXPECT_EQ(bar.Update(fields, kOnTheField, kBar, U""), Keyboard::kShow);
  EXPECT_EQ(bar.text(), "hi");
}

TEST(TextBar, ATapOnItBringsTheKeyboardBackAndOneElsewhereClosesIt) {
  nanommo::TextFields fields = Fields();
  TextBar bar = Open(fields);
  EXPECT_EQ(bar.Update(fields, kOnTheBar, kBar, U""), Keyboard::kShow);
  EXPECT_TRUE(bar.open());
  EXPECT_EQ(bar.Update(fields, kElsewhere, kBar, U""), Keyboard::kHide);
  EXPECT_FALSE(bar.open());
  EXPECT_FALSE(fields.editing().has_value());
}

TEST(TextBar, EscapeClosesItWithoutEndingTheField) {
  nanommo::TextFields fields = Fields();
  TextBar bar = Open(fields);
  // Android's Back comes as Escape. What's typed after it goes nowhere.
  EXPECT_EQ(bar.Update(fields, std::nullopt, kBar, U"hi\x1b!"),
            Keyboard::kHide);
  EXPECT_FALSE(bar.open());
  EXPECT_EQ(fields.TakeText(kChat), "hi");
  EXPECT_FALSE(fields.TakeEnter(kChat));
}

TEST(TextBar, ClosesWhenItsFieldIsGone) {
  nanommo::TextFields fields = Fields();
  TextBar bar = Open(fields);
  // The chat's window closed, so this frame shows no field.
  fields.Clear();
  EXPECT_EQ(bar.Update(fields, std::nullopt, kBar, U""), Keyboard::kHide);
  EXPECT_FALSE(bar.open());
}

TEST(TextBar, HidesAPasswordsField) {
  nanommo::TextFields fields;
  fields.Show({.id = kChat,
               .box = {.min = {100.0f, 300.0f}, .max = {400.0f, 330.0f}},
               .password = true});
  EXPECT_TRUE(Open(fields).password());
}

TEST(TextBar, IsAcrossTheTopOfTheScreenInsideItsSafeArea) {
  // A Pixel 6 on its side, in pixels, with its cutout on the left.
  const nanommo::Box box = nanommo::TextBarBox(
      {2400.0f, 1080.0f}, {.left = 128.0f, .bottom = 63.0f}, 2.0f);
  EXPECT_FLOAT_EQ(box.min.x, 128.0f + 24.0f);
  EXPECT_FLOAT_EQ(box.min.y, 24.0f);
  EXPECT_FLOAT_EQ(box.max.x, 2400.0f - 24.0f);
  EXPECT_FLOAT_EQ(box.max.y, 24.0f + 88.0f);
}

}  // namespace
