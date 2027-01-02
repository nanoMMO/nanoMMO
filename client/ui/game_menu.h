#ifndef NANOMMO_CLIENT_UI_GAME_MENU_H_
#define NANOMMO_CLIENT_UI_GAME_MENU_H_

#include <array>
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
  kParty,
  kGuild,
  kFriends,
  kSettings,
};

inline constexpr int kMenuTabs = 9;

/// Content area of a tab, in screen coordinates.
struct MenuPage {
  ImVec2 min;
  ImVec2 max;
  bool small = false;

  float wide() const { return max.x - min.x; }
  float tall() const { return max.y - min.y; }
};

/// The column of tabs, in pixels.
struct TabColumn {
  /// Of a name, below the asked one where the column is too short for it.
  float size = 0.0f;
  /// From one tab to the next.
  float step = 0.0f;
  float wide = 0.0f;
  /// False for icons alone.
  bool names = true;
};

/// names are the widths of the names at size. room is for the column and the
/// page together. The names go where they'd leave the page less than least.
TabColumn StackTabs(const std::array<float, kMenuTabs>& names, float size,
                    float step, ImVec2 room, float least);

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
///  |                                                          X |
///  | Character  +--------------------------------------------+  |
///  | Skills     | MenuPage from Begin(), drawn by the window |  |  DrawTabs
///  | Quests     | that owns the open tab, see                |  |
///  | Map        | Windows::BuildMenu()                       |  |
///  | ...        +--------------------------------------------+  |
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
  void Open() { Open(tab_); }
  void Close() { open_ = false; }
  /// Closes the menu and keeps it closed, as while the player is dead.
  void set_shut(bool shut);
  void Toggle(MenuTab tab);
  void Turn(int by);

  void Keys();
  /// By KeysInUse(). The key of a tab toggles it, those that turn the camera
  /// and the arrows switch tabs, and those that walk close the menu. Not while
  /// CommandHeld().
  void Press(int key);
  /// Goes to a tab of the open menu, 1 for the first and 9 for the last.
  void Pick(int number);
  /// Closes the map opened by holding Tab.
  void Release(int key);

  bool helps() const { return helps_; }
  void set_helps(bool helps) { helps_ = helps; }

  /// Whether the board hides the whole world, which needs no drawing then.
  bool covers() const {
    return open_ && shown_ >= 1.0f && !view_ && viewed_ <= 0.0f;
  }
  /// Leaves the world in sight at the right, to preview graphics settings.
  void set_view(bool view) { view_ = view; }

  /// nullopt while closed. If set, call End() after drawing the content.
  std::optional<MenuPage> Begin(const MenuHealth& health);
  /// Bottom center of the hotbar on the Skills tab.
  static Vector2 bar();
  void End();

 private:
  /// Sets column_ and page_ for the size of the screen.
  void Arrange();
  /// The charred wood behind the page and the tabs.
  void DrawBoard() const;
  void DrawTabs();
  void DrawHealth(const MenuPage& page);
  /// A cut across the screen and what the blow took, at the foot of it.
  void DrawBlow(float foot);

  void ToggleSettings(bool helps);

  bool open_ = false;
  bool shut_ = false;
  bool map_held_ = false;
  bool helps_ = false;
  bool view_ = false;
  float viewed_ = 0.0f;
  MenuTab tab_ = MenuTab::kCharacter;
  float shown_ = 0.0f;
  /// Tab transition from 0 to 1, and the direction, -1 or 1.
  float turned_ = 1.0f;
  float side_ = 0.0f;
  /// Seconds since the last blow, and the health it took.
  float since_ = 1e9f;
  int lost_ = 0;
  MenuHealth health_;
  MenuPage page_;
  TabColumn column_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GAME_MENU_H_
