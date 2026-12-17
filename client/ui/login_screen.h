#ifndef NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_
#define NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "client/render/offscreen.h"
#include "client/render/renderer.h"
#include "common/content/figures.pb.h"
#include "common/content/items.h"
#include "common/content/rig.pb.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The screens before the world, for logging in, picking a world, then entering
/// as, deleting or making a character, which is drawn as it is and turned with
/// the mouse, over embers rising in the dark.
class LoginScreen {
 public:
  /// The preview's size, in pixels: enough for it to be sharp at its size on
  /// a 4K screen.
  static constexpr int kPreviewWidth = 1200;
  static constexpr int kPreviewHeight = 1200;

  /// With the ClientHash of this client's content, to tell the worlds that
  /// have other content apart, its items, to dress a new character in the kit
  /// it'll start with, and its figures and rig, for the looks to choose from.
  LoginScreen(uint64_t content, const ItemTable& items,
              const figures::Figures& figures, const rig::Rig& rig)
      : content_(content), items_(items), figures_(figures), rig_(rig) {}

  /// Draws the screen we're on, and returns what to ask the login server, if
  /// there's anything: a login, a new account, the characters again, a new or
  /// a deleted character, or a token to enter the world as one.
  std::optional<protocol::LoginRequest> Build();

  /// Draws the character picked, for the characters' screen, or the one being
  /// made, as it's turned, before the frame.
  void Render(const Renderer& renderer);

  /// What the login server said to what Build asked: the session, the worlds
  /// and the characters, or an error, such as a name that's taken. A session
  /// that's run out goes back to the login.
  void Show(const protocol::LoginReply& reply);
  void ShowError(std::string error) { error_ = std::move(error); }
  /// Replaces the login with a panel saying the connection to the servers was
  /// lost and why, until the player presses Continue.
  void ShowLost(std::string lost) { lost_ = std::move(lost); }

  /// Puts a Server host button beside Play offline, which opens a Server row
  /// under them, which starts with the address and shows the hint while it's
  /// empty.
  void set_server(const std::string& address, std::string hint);
  /// The address in the Server row, as it's typed.
  std::string server() const { return server_.data(); }
  /// A line under the Server row, such as how the client checks the servers
  /// there, while it isn't empty.
  void set_server_note(std::string note) { server_note_ = std::move(note); }
  /// Whether the client is asking the servers on another thread, which turns
  /// the screen's buttons off and shows Connecting… in place of an error.
  void set_connecting(bool connecting) { connecting_ = connecting; }

  /// Whether the player asked to play offline, once.
  bool TakeOffline() { return std::exchange(offline_, false); }

  /// In place of the login, asks whether to trust the authority of the server
  /// at the address, which the client hasn't met, with its SHA-256
  /// fingerprint, until the player answers with Trust or Cancel.
  void AskTrust(const std::string& address, const std::string& fingerprint);
  /// Replaces the login with a warning that the server at the address sent a
  /// certificate from another authority than the one trusted on the day, with
  /// both fingerprints, until the player picks Trust or Cancel.
  void ShowChanged(const std::string& address, const std::string& day,
                   const std::string& trusted, const std::string& fingerprint);

  enum class Answer { kNone, kTrust, kCancel };
  /// The player's answer to either, once.
  Answer TakeAnswer() { return std::exchange(answer_, Answer::kNone); }

  /// The world picked, which a token from an enter request is for.
  const std::optional<protocol::WorldListing>& world() const { return world_; }
  /// The name of the character picked, once it's entering.
  std::string character_name() const;

  /// The character as the preview draws it: its looks, or its id, which they
  /// come from for a character from before there were looks to choose, and
  /// what it wears, or the kit a fresh one starts with.
  static Figure FigureOf(
      const protocol::CharacterListing& character, const ItemTable& items,
      const figures::Figures& figures = figures::Figures::default_instance());

 private:
  enum class Step { kAccount, kWorlds, kCharacters, kCreate };

  std::optional<protocol::LoginRequest> BuildAccount();
  void BuildQuestion();
  void BuildLost();
  std::optional<protocol::LoginRequest> BuildWorlds();
  std::optional<protocol::LoginRequest> BuildCharacters();
  std::optional<protocol::LoginRequest> BuildCreate();
  /// The character on its stage, in the middle, to turn and look at, no lower
  /// than bottom.
  void DrawStage(float bottom);
  /// To the screen that makes a character, which starts with looks picked at
  /// random, so that no two players start out alike.
  void StartCreating();
  void PickAnyLooks();
  /// The character being made, as the preview draws it.
  protocol::CharacterListing Draft() const;
  /// A request with the session, for what comes after the login.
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
  /// When the list of worlds last asked for itself, by ImGui's clock.
  double listed_at_ = 0.0;
  std::optional<protocol::WorldListing> world_;
  // The character picked, by its id, and how the preview's turned.
  uint32_t picked_ = 0;
  float turn_ = 0.0f;
  bool deleting_ = false;
  // Longer than an address can be, so the parser sees one that's too long.
  std::array<char, 300> server_{};
  std::optional<std::string> server_hint_;
  std::string server_note_;
  // Whether the Server host button has opened the Server row.
  bool server_open_ = false;
  bool offline_ = false;
  bool connecting_ = false;
  // A question about a server's authority, which the login waits on, with the
  // fingerprint of the one trusted before, when it changed.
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
  // How the character being made looks, so far.
  protocol::Looks looks_;
  std::string error_;
  // Why the connection was lost, while its panel is up.
  std::string lost_;
  Offscreen preview_{kPreviewWidth, kPreviewHeight};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LOGIN_SCREEN_H_
