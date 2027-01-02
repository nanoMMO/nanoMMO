#ifndef NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_
#define NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "client/figures/animator.h"
#include "client/render/graphics.h"
#include "client/render/login_scene.h"
#include "client/ui/settings.h"
#include "common/content/figures.pb.h"
#include "common/content/items.h"
#include "common/content/rig.pb.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The login UI for the account, character, world and creation, as steps in one
/// column. Build() returns the LoginRequest, Session sends it, and Show() takes
/// the reply.
///
/// ```
///             session token
///  kAccount ------+-------> kCharacters --enter--> world
///     ^           |          |      ^
///     |           +----> kWorlds    +------- kCreate
///     |           |                             ^
///     |           +-- no characters there ------+
///     +-- GoBack(), reply without session
/// ```
///
/// Choose() picks the step after the token, by ServerSettings and the lists.
/// Each step repeats the request periodically to refresh them.
class LoginScreen {
 public:
  /// content is the ClientHash() of this client, to flag mismatched worlds.
  LoginScreen(uint64_t content, const ItemTable& items,
              const figures::Figures& figures, const rig::Rig& rig)
      : content_(content), items_(items), figures_(figures), rig_(rig) {}

  /// The username, world and character to start with.
  void Remember(const ServerSettings& last);

  /// For the options on the account step, which are left out without it.
  void set_graphics(GraphicsSettings* graphics) { graphics_ = graphics; }
  /// Opens them, with a line that the last visit crashed.
  void ShowCrashed();
  bool graphics_open() const { return graphics_open_; }

  std::optional<protocol::LoginRequest> Build();

  LoginView View() const;
  /// Screen positions from LoginScene. shown is the opacity, [0, 1].
  void set_scene(LoginSpots spots, float shown) {
    spots_ = std::move(spots);
    scene_ = shown;
  }

  void Show(const protocol::LoginReply& reply);
  /// What an error is about, whose field gets a red edge.
  enum class About { kForm, kUsername, kPassword, kServer };
  void ShowError(std::string error, About about = About::kForm);
  /// Asks for the worlds until the one played in is back after a restart, and
  /// then goes in again.
  ///
  /// ```
  ///  lost --> asks each 2 s --world not listed--> restarting --listed--> enter
  ///             |                                     |
  ///             +-------------- Continue -------------+----> step()
  /// ```
  ///
  /// A world that stays listed has dropped this player alone, who goes on by
  /// hand. Two clients of one character would else throw each other out.
  void ShowLost(std::string lost);
  /// The servers have another version of the game, or all worlds other content.
  bool outdated() const;

  void set_server(const std::string& address, std::string hint);
  std::string server() const { return server_.data(); }
  void set_server_note(std::string note) { server_note_ = std::move(note); }
  void set_connecting(bool connecting) { connecting_ = connecting; }

  /// One step back, on Escape or Android's Back. Ignored while typing.
  void GoBack();

  bool TakeOffline() { return std::exchange(offline_, false); }

  void AskTrust(const std::string& address, const std::string& fingerprint);
  /// Warns that the CA differs from the one trusted on day.
  void ShowChanged(const std::string& address, const std::string& day,
                   const std::string& trusted, const std::string& fingerprint);

  enum class Answer { kNone, kTrust, kCancel };
  Answer TakeAnswer() { return std::exchange(answer_, Answer::kNone); }

  enum class Step { kAccount, kWorlds, kCharacters, kCreate };
  Step step() const { return step_; }

  const std::optional<protocol::WorldListing>& world() const { return world_; }
  std::string character_name() const;

  /// Characters without saved looks get them from their id.
  static Figure FigureOf(
      const protocol::CharacterListing& character, const ItemTable& items,
      const figures::Figures& figures = figures::Figures::default_instance());

 private:
  struct Entry {
    std::string name;
    int players = 0;
    bool listed = false;
    bool matches = false;
  };

  struct Question {
    bool changed = false;
    std::string address;
    std::string fingerprint;
    std::string day;
    std::string trusted;
  };

  using Request = std::optional<protocol::LoginRequest>;

  Request BuildAccount();
  void BuildGraphics();
  /// The version, and the link to the credits.
  void BuildFooter();
  void BuildCredits();
  void BuildQuestion();
  Request BuildLost();
  Request BuildOutdated();
  void LeaveServer();
  Request BuildWorlds();
  Request BuildCharacters();
  Request BuildCreate();
  /// Clicks and drags on the characters in the scene. True for a double click
  /// on the one in front.
  bool BuildStage(const std::vector<const protocol::CharacterListing*>& here);
  /// The error in a box over the form, whose corner and width are given, or
  /// next to it if that's higher than `ceiling`.
  void BuildError(ImVec2 form, float wide, float ceiling);
  /// The buttons that answer the question whether to delete a character.
  bool BuildDeletion(const protocol::CharacterListing& character);

  std::vector<Entry> Entries() const;
  /// Worlds this client can join.
  std::vector<const protocol::WorldListing*> Open() const;
  /// Goes to the characters or their creation in the world that fits best, or
  /// to the list of worlds.
  void Choose();
  void GoTo(Step step);
  void GoIn(const protocol::WorldListing& world);
  void Pick(uint32_t character);
  void LogOut();
  bool Refresh(double every);
  /// Takes in a list that came after a loss of the connection.
  void FindWorldAgain();
  bool Busy() const { return connecting_ && !quiet_; }
  void StartCreating();
  protocol::CharacterListing Draft() const;
  protocol::LoginRequest WithSession() const;
  std::vector<const protocol::CharacterListing*> Here() const;
  int CountIn(const std::string& world) const;

  uint64_t content_;
  const ItemTable& items_;
  const figures::Figures& figures_;
  const rig::Rig& rig_;
  Step step_ = Step::kAccount;
  ServerSettings last_;
  std::string session_;
  std::string server_version_;
  std::vector<protocol::WorldListing> worlds_;
  std::vector<protocol::CharacterListing> characters_;
  /// Index into Entries() for the arrow keys.
  int selected_world_ = 0;
  double listed_at_ = 0.0;
  std::optional<protocol::WorldListing> world_;
  uint32_t picked_ = 0;
  float turn_ = 0.0f;
  bool deleting_ = false;
  /// The form makes an account instead of logging in.
  bool registering_ = false;
  // Longer than a valid address, for the parser to report overlong input.
  std::array<char, 300> server_{};
  std::optional<std::string> server_hint_;
  std::string server_note_;
  bool server_open_ = false;
  GraphicsSettings* graphics_ = nullptr;
  bool graphics_open_ = false;
  bool credits_open_ = false;
  bool crashed_ = false;
  bool offline_ = false;
  bool connecting_ = false;
  bool quiet_ = false;
  std::optional<Question> question_;
  Answer answer_ = Answer::kNone;
  std::array<char, 17> username_{};
  std::array<char, 129> password_{};
  std::array<char, 17> new_name_{};
  protocol::Looks looks_;
  std::string error_;
  double error_since_ = 0.0;
  About about_ = About::kForm;
  std::string lost_;
  /// The world was missing from a list since.
  bool restarting_ = false;
  bool back_up_ = false;
  uint32_t played_ = 0;
  LoginSpots spots_;
  float scene_ = 0.0f;
  /// Moves the keyboard to the form's first empty field.
  bool refocus_ = true;
  Step shown_step_ = Step::kAccount;
  double shown_since_ = 0.0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_
