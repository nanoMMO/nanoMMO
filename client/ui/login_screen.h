#ifndef NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_
#define NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "client/render/login_scene.h"
#include "common/content/figures.pb.h"
#include "common/content/items.h"
#include "common/content/rig.pb.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The login UI for the account, world, character selection and creation.
/// Build() returns the LoginRequest, Session sends it, and Show() takes the
/// reply.
///
/// ```
///  kAccount --session token--> kWorlds --pick--> kCharacters <--> kCreate
///     ^                           ^                  |    |
///     +-- reply without session   +---- GoBack() ----+    +-- enter --> world
/// ```
///
/// kWorlds repeats its request every few seconds to refresh the list.
class LoginScreen {
 public:
  /// content is the ClientHash() of this client, to flag
  /// worlds with other content.
  LoginScreen(uint64_t content, const ItemTable& items,
              const figures::Figures& figures, const rig::Rig& rig)
      : content_(content), items_(items), figures_(figures), rig_(rig) {}

  /// Draws the UI. Returns a request for the login server
  /// when there's one to send.
  std::optional<protocol::LoginRequest> Build();

  /// Camera target and state for LoginScene.
  LoginView View() const;
  /// Screen positions of the scene's gates and characters. shown is the
  /// opacity of the scene, [0, 1].
  void set_scene(LoginSpots spots, float shown) {
    spots_ = std::move(spots);
    scene_ = shown;
  }

  void Show(const protocol::LoginReply& reply);
  void ShowError(std::string error);
  void ShowLost(std::string lost) { lost_ = std::move(lost); }

  void set_server(const std::string& address, std::string hint);
  std::string server() const { return server_.data(); }
  void set_server_note(std::string note) { server_note_ = std::move(note); }
  void set_connecting(bool connecting) { connecting_ = connecting; }
  /// Strength of the camera shake, [0, 1], from GraphicsSettings::heavy_blows.
  void set_jolts(float jolts) { jolts_ = jolts; }

  /// One step back, on Escape or Android's Back. Ignored while typing.
  void GoBack();

  bool TakeOffline() { return std::exchange(offline_, false); }

  /// Asks whether to trust a CA, shown by its SHA-256 fingerprint.
  void AskTrust(const std::string& address, const std::string& fingerprint);
  /// Warns that the CA differs from the one trusted on day.
  void ShowChanged(const std::string& address, const std::string& day,
                   const std::string& trusted, const std::string& fingerprint);

  enum class Answer { kNone, kTrust, kCancel };
  Answer TakeAnswer() { return std::exchange(answer_, Answer::kNone); }

  const std::optional<protocol::WorldListing>& world() const { return world_; }
  std::string character_name() const;

  /// Characters without saved looks get them from their id.
  static Figure FigureOf(
      const protocol::CharacterListing& character, const ItemTable& items,
      const figures::Figures& figures = figures::Figures::default_instance());

 private:
  enum class Step { kAccount, kWorlds, kCharacters, kCreate };

  struct Entry {
    std::string name;
    int players = 0;
    bool listed = false;
    bool matches = false;
  };

  std::optional<protocol::LoginRequest> BuildAccount();
  void BuildQuestion();
  void BuildLost();
  std::optional<protocol::LoginRequest> BuildWorlds();
  std::optional<protocol::LoginRequest> BuildCharacters();
  std::optional<protocol::LoginRequest> BuildCreate();
  /// Listed worlds, then unlisted ones that have characters.
  std::vector<Entry> Entries() const;
  LoginSpot SpotOf(const std::vector<LoginSpot>& spots, int i, int count) const;
  /// Buttons to scroll to spots off screen. Returns -1, 1,
  /// or 0 if none was pressed.
  int SideArrows(const std::vector<LoginSpot>& spots, int at, int count) const;
  /// Returns the index on a double click.
  std::optional<int> BuildGates(const std::vector<Entry>& entries);
  /// Returns true on a double click on the selected character.
  bool BuildCamp(const std::vector<const protocol::CharacterListing*>& here);
  bool BuildBack(const char* label);
  /// Seconds since the current step started.
  float Since() const;
  /// Fade-in of the current step, [0, 1].
  float Appeared() const;
  /// Decays from 1 to 0 after an error reply.
  float Refusal() const;
  /// A request is pending, not counting background refreshes.
  bool Busy() const { return connecting_ && !quiet_; }
  void StartCreating();
  void PickAnyLooks();
  protocol::CharacterListing Draft() const;
  protocol::LoginRequest WithSession() const;
  /// Characters in the selected world, oldest first.
  std::vector<const protocol::CharacterListing*> Here() const;
  int CountIn(const std::string& world) const;

  uint64_t content_;
  const ItemTable& items_;
  const figures::Figures& figures_;
  const rig::Rig& rig_;
  Step step_ = Step::kAccount;
  std::string session_;
  std::vector<protocol::WorldListing> worlds_;
  std::vector<protocol::CharacterListing> characters_;
  int selected_world_ = 0;
  double listed_at_ = 0.0;
  std::optional<protocol::WorldListing> world_;
  uint32_t picked_ = 0;
  float turn_ = 0.0f;
  bool deleting_ = false;
  // Longer than a valid address, for the parser to report overlong input.
  std::array<char, 300> server_{};
  std::optional<std::string> server_hint_;
  std::string server_note_;
  bool server_open_ = false;
  bool offline_ = false;
  bool connecting_ = false;
  /// The pending request is a background refresh of the list.
  bool quiet_ = false;
  float jolts_ = 1.0f;
  int refused_ = 0;
  int shown_refused_ = 0;
  double refused_at_ = -10.0;
  /// Focus the password field after an error.
  bool retype_ = false;
  struct Question {
    bool changed = false;
    std::string address;
    std::string fingerprint;
    std::string day;
    std::string trusted;
  };
  std::optional<Question> question_;
  Answer answer_ = Answer::kNone;
  std::array<char, 17> username_{};
  std::array<char, 129> password_{};
  std::array<char, 17> new_name_{};
  protocol::Looks looks_;
  std::string shown_looks_;
  int restyled_ = 0;
  std::string error_;
  std::string lost_;
  LoginSpots spots_;
  float scene_ = 0.0f;
  Step shown_step_ = Step::kAccount;
  double shown_since_ = 0.0;
  int pointed_world_ = -1;
  /// Points. Height of the login form without and with its optional rows.
  float form_height_ = 0.0f;
  float whole_height_ = 0.0f;
  /// Character id of the name shown at the bottom, and when it appeared.
  uint32_t named_ = 0;
  double named_at_ = 0.0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_
