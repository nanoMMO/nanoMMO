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

/// The screens before the world, from the login to the character.
class LoginScreen {
 public:
  /// content is this client's ClientHash, to tell which worlds match.
  LoginScreen(uint64_t content, const ItemTable& items,
              const figures::Figures& figures, const rig::Rig& rig)
      : content_(content), items_(items), figures_(figures), rig_(rig) {}

  /// Returns what to ask the login server.
  std::optional<protocol::LoginRequest> Build();

  /// What the scene behind it shows.
  LoginView View() const;
  /// Where the scene has it, with how much of the scene shows, from 0 to 1.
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
  /// From 0 to 1, as GraphicsSettings::heavy_blows, for how much it shakes.
  void set_jolts(float jolts) { jolts_ = jolts; }

  /// For Escape, and for Back on a phone. A field that's typed in keeps it.
  void GoBack();

  bool TakeOffline() { return std::exchange(offline_, false); }

  /// Asks whether to trust an authority, by its SHA-256 fingerprint.
  void AskTrust(const std::string& address, const std::string& fingerprint);
  /// Warns that the server's authority isn't the one trusted on the day.
  void ShowChanged(const std::string& address, const std::string& day,
                   const std::string& trusted, const std::string& fingerprint);

  enum class Answer { kNone, kTrust, kCancel };
  Answer TakeAnswer() { return std::exchange(answer_, Answer::kNone); }

  const std::optional<protocol::WorldListing>& world() const { return world_; }
  std::string character_name() const;

  /// An older character's looks go by its id.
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
  /// The worlds listed, and then those that are down with characters in them.
  std::vector<Entry> Entries() const;
  LoginSpot SpotOf(const std::vector<LoginSpot>& spots, int i, int count) const;
  /// To those off the screen beside this one. Returns -1, 1, or 0 for neither.
  int SideArrows(const std::vector<LoginSpot>& spots, int at, int count) const;
  /// Returns one that's double-clicked.
  std::optional<int> BuildGates(const std::vector<Entry>& entries);
  /// Whether the one who's picked is double-clicked.
  bool BuildCamp(const std::vector<const protocol::CharacterListing*>& here);
  bool BuildBack(const char* label);
  /// In seconds since the step began.
  float Since() const;
  /// From 0 to 1, since the step began.
  float Appeared() const;
  /// From 1 as the login server says no, down to 0.
  float Refusal() const;
  /// Whether it's asked something the player waits for.
  bool Busy() const { return connecting_ && !quiet_; }
  void StartCreating();
  void PickAnyLooks();
  protocol::CharacterListing Draft() const;
  protocol::LoginRequest WithSession() const;
  /// The characters in the world picked, the oldest first.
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
  // Longer than an address can be, for the parser to see one that's too long.
  std::array<char, 300> server_{};
  std::optional<std::string> server_hint_;
  std::string server_note_;
  bool server_open_ = false;
  bool offline_ = false;
  bool connecting_ = false;
  /// For a list that's asked for again on its own.
  bool quiet_ = false;
  float jolts_ = 1.0f;
  int refused_ = 0;
  int shown_refused_ = 0;
  double refused_at_ = -10.0;
  /// The password again, once there's an answer.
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
  /// In points, the login form's without the rows that come and go, and with.
  float form_height_ = 0.0f;
  float whole_height_ = 0.0f;
  /// Whose name is at the bottom, since when.
  uint32_t named_ = 0;
  double named_at_ = 0.0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_
