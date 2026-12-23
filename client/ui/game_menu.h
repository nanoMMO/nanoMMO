#ifndef NANOMMO_CLIENT_UI_GAME_MENU_H_
#define NANOMMO_CLIENT_UI_GAME_MENU_H_

#include <cstdint>
#include <optional>

#include <imgui.h>
#include <raylib.h>

namespace nanommo {

/// In display order.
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

/// Content area of a tab, in screen coordinates.
struct MenuPage {
  ImVec2 min;
  ImVec2 max;
  /// Compact layout for a touch screen.
  bool small = false;

  float wide() const { return max.x - min.x; }
  float tall() const { return max.y - min.y; }
};

/// State for the health line at the bottom.
struct MenuHealth {
  int health = 0;
  int most = 1;
  int level = 1;
  /// Progress to the next level, [0, 1].
  float experience = 0.0f;
};

/// Full-screen menu with one tab per window. The sizes are in game_menu.cc.
///
/// ```
///  +------------------------------------------------------------+
///  | Q  Character  Skills  Quests  Map  Crafting ...  E       X |  DrawTabs
///  |                                                            |
///  |  +------------------------------------------------------+  |
///  |  | MenuPage from Begin(), drawn by the window that owns |  |
///  |  | the open tab, see Windows::BuildMenu()               |  |
///  |  +------------------------------------------------------+  |
///  |                                                            |
///  |  health line after a hit, or the hotbar on Skills          |  DrawHealth
///  +------------------------------------------------------------+
/// ```
class GameMenu {
 public:
  bool open() const { return open_; }
  /// Also true during the closing animation.
  bool showing() const { return open_ || shown_ > 0.0f; }
  MenuTab tab() const { return tab_; }

  void Open(MenuTab tab);
  /// Reopens the last tab.
  void Open() { Open(tab_); }
  void Close() { open_ = false; }
  /// Closes the menu if the tab is already open.
  void Toggle(MenuTab tab);
  /// Moves by tabs to the right, wrapping around.
  void Turn(int by);

  /// Forwards this frame's key events to Press() and Release().
  void Keys();
  /// Tab keys toggle their tab, H and O the help and the settings. Q, E, Left
  /// and Right switch tabs, WASD closes the menu.
  void Press(int key);
  /// Closes the map opened by holding Tab.
  void Release(int key);

  /// The settings tab shows the help.
  bool helps() const { return helps_; }
  void set_helps(bool helps) { helps_ = helps; }

  /// Strength of the blur behind the menu, [0, 1]. Drops for a moment on a hit.
  float veil() const;
  /// Keeps the right side unblurred, to preview graphics settings.
  void set_view(bool view) { view_ = view; }
  /// Width of the blurred area as a fraction of the screen, from the left.
  float veiled() const;

  /// Returns the content area, or nullopt while closed. If set, call End()
  /// after drawing the content.
  std::optional<MenuPage> Begin(const MenuHealth& health);
  /// Bottom center of the hotbar on the Skills tab.
  static Vector2 bar();
  /// Draws the tabs and, for a while after a hit, the health line.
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
  /// Tab transition from 0 to 1, and its direction, -1 or 1.
  float turned_ = 1.0f;
  float side_ = 0.0f;
  /// Hit flash, decays from 1 to 0.
  float struck_ = 0.0f;
  /// Seconds since the last hit.
  float since_ = 1e9f;
  int lost_ = 0;
  MenuHealth health_;
  MenuPage page_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GAME_MENU_H_
