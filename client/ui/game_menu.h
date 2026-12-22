#ifndef NANOMMO_CLIENT_UI_GAME_MENU_H_
#define NANOMMO_CLIENT_UI_GAME_MENU_H_

#include <cstdint>
#include <optional>

#include <imgui.h>
#include <raylib.h>

namespace nanommo {

/// In their order from the left.
enum class MenuTab : uint8_t {
  kCharacter,
  kSkills,
  kQuests,
  kMap,
  kCrafting,
  kSocial,
  kSettings,
};

inline constexpr int kMenuTabs = 7;

/// Where a tab has its content, on the screen.
struct MenuPage {
  ImVec2 min;
  ImVec2 max;
  /// A phone's, which has room for less.
  bool small = false;

  float wide() const { return max.x - min.x; }
  float tall() const { return max.y - min.y; }
};

/// Your health along its foot, as the world goes on behind it.
struct MenuHealth {
  int health = 0;
  int most = 1;
  int level = 1;
  /// From 0 to 1.
  float experience = 0.0f;
};

/// The full-screen menu, on Escape and each tab's key.
class GameMenu {
 public:
  bool open() const { return open_; }
  /// It's open, or on its way out.
  bool showing() const { return open_ || shown_ > 0.0f; }
  MenuTab tab() const { return tab_; }

  void Open(MenuTab tab);
  /// At the tab it was closed on.
  void Open() { Open(tab_); }
  void Close() { open_ = false; }
  /// Opens it at the tab, and closes it when that's the one in front.
  void Toggle(MenuTab tab);
  /// To the tab that many places to the right, and round at the ends.
  void Turn(int by);

  /// Gives it the keys of this frame.
  void Keys();
  /// Each tab has a key, and H and O have the last one's two halves. Q, E and
  /// the arrows turn the tabs, and a walking key closes it.
  void Press(int key);
  /// Tab has the map up while it's held.
  void Release(int key);

  /// What the last tab shows, the help or the settings.
  bool helps() const { return helps_; }
  void set_helps(bool helps) { helps_ = helps; }

  /// How far the world behind it goes soft and dark, from 0 to 1. A blow brings
  /// the world back for a moment.
  float veil() const;
  /// Leaves the world clear at the right, to show what a setting does to it.
  void set_view(bool view) { view_ = view; }
  /// How far from the left the veil goes, as a share of the screen.
  float veiled() const;

  /// Returns where the tab's content goes, for End to
  /// be called after it, and std::nullopt while it's closed.
  std::optional<MenuPage> Begin(const MenuHealth& health);
  /// The middle of the hotbar's foot, under the skills.
  static Vector2 bar();
  /// Goes over the content with the tabs, and with your health on the
  /// character's tab, or on each for a while after a blow.
  void End();

 private:
  void DrawTabs(const MenuPage& page);
  void DrawHealth(const MenuPage& page);

  void ToggleSettings(bool helps);

  bool open_ = false;
  bool map_held_ = false;
  bool helps_ = false;
  bool view_ = false;
  float viewed_ = 0.0f;
  MenuTab tab_ = MenuTab::kCharacter;
  float shown_ = 0.0f;
  /// From 0 as a tab comes to the front to 1, and the side it comes from.
  float turned_ = 1.0f;
  float side_ = 0.0f;
  /// From 1 as a blow lands to 0.
  float struck_ = 0.0f;
  /// In seconds since the last one.
  float since_ = 1e9f;
  int lost_ = 0;
  MenuHealth health_;
  MenuPage page_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GAME_MENU_H_
