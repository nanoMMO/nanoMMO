#ifndef NANOMMO_CLIENT_PLATFORM_KEY_TABLE_H_
#define NANOMMO_CLIENT_PLATFORM_KEY_TABLE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nanommo {

/// What a player can give a key to. The first four are in the order of
/// MovementOf(), and the slots of the hotbar follow one another.
enum class Action : uint8_t {
  kWalkAhead,
  kWalkBack,
  kWalkLeft,
  kWalkRight,
  kRun,
  kJump,
  kDash,
  kNextTarget,
  kUse,
  kDrink,
  kSlot1,
  kSlot2,
  kSlot3,
  kSlot4,
  kSlot5,
  kSlot6,
  kSlot7,
  kSlot8,
  kSlot9,
  kSlot10,
  kTurnLeft,
  kTurnRight,
  kTiltUp,
  kTiltDown,
  kCharacter,
  kBag,
  kSkills,
  kQuests,
  kMap,
  kCrafting,
  kParty,
  kGuild,
  kFriends,
  kMount,
  kHelp,
  kSettings,
  kPhoto,
  kNumbers,
};
inline constexpr std::size_t kActions =
    static_cast<std::size_t>(Action::kNumbers) + 1;

/// The slot of a row of the hotbar, 0 to 9.
constexpr Action SlotAction(int slot) {
  return static_cast<Action>(static_cast<int>(Action::kSlot1) + slot);
}

/// The key of each action, as raylib's KeyboardKey. A key has one action, and
/// an action has one key.
///
/// ```
///   Input, GameMenu, App            which key is Action::kBag?   Of()
///   the help, the tips, the hints   what is printed on it?       KeyName()
///   the Controls page               give it another              Give()
/// ```
///
/// A key is a place on the keyboard, named after an American one, and W A S D
/// are where a French keyboard has Z Q S D.
class KeyTable {
 public:
  /// With the usual keys.
  KeyTable();

  int Of(Action action) const { return keys_[Index(action)]; }
  std::optional<Action> ActionOf(int key) const;

  /// The action that had the key gets the old one of this action. False for a
  /// key that MayHave() refuses.
  bool Give(Action action, int key);

  /// Without the keys that the game needs, such as Escape, Enter, Tab
  /// and those held for a shortcut.
  static bool MayHave(int key);

  bool operator==(const KeyTable&) const = default;

 private:
  static constexpr std::size_t Index(Action action) {
    return static_cast<std::size_t>(action);
  }

  std::array<int, kActions> keys_;
};

/// Names an action in settings.txtpb, such as "walk_ahead".
std::string_view CodeOf(Action action);
std::optional<Action> ActionNamed(std::string_view code);

/// The table that the functions below and the texts of the interface use.
const KeyTable& KeysInUse();
void UseKeys(const KeyTable& keys);

/// The key, or the button of a gamepad (PlayersPad()). The right Shift counts
/// as the left one, and an arrow turns the camera unless the player gave it to
/// another action.
bool KeyPressed(Action action);
bool KeyHeld(Action action);

/// The key that went down in this frame, if MayHave() allows it.
std::optional<int> PressedKey();

/// Call in each frame in which the next key is a new one for an action.
void WaitForKey();
/// The key in this frame is that one, and does what it did before in none.
bool WaitingForKey();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_KEY_TABLE_H_
