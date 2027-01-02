#ifndef NANOMMO_CLIENT_NET_VIEWER_H_
#define NANOMMO_CLIENT_NET_VIEWER_H_

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"

#include "client/net/link.h"
#include "client/net/rehearsal.h"
#include "common/content/content.h"
#include "common/protocol/drops.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"
#include "server/world/units.h"
#include "server/world/weather.h"

namespace nanommo {

/// A world of the one creature or character that `--view` shows, at 20
/// snapshots a second.
///
/// ```
///   data/*.txtpb ----Reload---> Content --MonsterOf--> subject_, or
///   ViewerWindow --Pick, Play-> motion_, which_        rehearsal_
///   App ---------Advance------> due_ ------Poll, Show-----+--> world()
/// ```
class Viewer final : public Link {
 public:
  /// How the time of the scene runs, which the camera doesn't share.
  struct Playing {
    float speed = 1.0f;
    bool paused = false;
    /// One pose further in the next Advance(), also while paused.
    bool steps = false;
    bool repeats = true;
  };

  /// The cinematic that the App plays in the land.
  struct Screening {
    /// 0 without one.
    uint32_t cinematic = 0;
    /// To start from.
    int shot = 0;
    /// Changes with each start.
    uint32_t start = 0;
  };

  /// Starts on what has this name, a creature, a skill, an item, a cinematic or
  /// a land, or on the first creature.
  Viewer(const Content& content, std::string_view name);

  void Pick(uint32_t kind);
  /// Brings the character on, with the creature as the target.
  void Enter();
  /// Puts the item on the character, or takes it off.
  void Wear(items::Slot slot, uint32_t item);
  void Go(int land);
  /// `which` is the id of a skill, or the number of a swing from 1. An attack
  /// without one draws the swings by lot, as in the game. The skills of the
  /// character include each EmoteSkill().
  void Play(protocol::Motion motion, uint32_t which = 0);
  /// Plays a cinematic from one of the shots, until something else is picked.
  void Watch(uint32_t cinematic, int shot = 0);
  const Screening& screening() const { return screening_; }
  /// The shot that is on now, where Reload() starts again.
  void Reached(int shot) { reached_ = shot; }
  int reached() const { return reached_; }
  /// Returns the seconds that the scene moves on in a frame of `seconds`.
  float Advance(float seconds);

  const Content& content() const { return content_; }
  uint32_t kind() const { return subject_.kind; }
  int land() const { return land_; }
  SkyOverride& sky() { return sky_; }
  /// nullptr while the creature is on.
  const Rehearsal* character() const {
    return acts_ ? rehearsal_.get() : nullptr;
  }
  protocol::Motion motion() const { return motion_; }
  uint32_t which() const { return which_; }
  /// Figure::variant of the swing picked.
  std::optional<uint32_t> variant() const {
    return !acts_ && motion_ == protocol::MOTION_ATTACK && which_ > 0
               ? std::optional(which_ - 1)
               : std::nullopt;
  }
  Playing& playing() { return playing_; }
  const std::string& problem() const { return problem_; }

  /// Keeps the pick, and the old content if the new one has a mistake.
  void Reload(const absl::StatusOr<Content>& content,
              const std::vector<std::string>& saved);

  void Poll() override;
  /// The movement keys walk it through the land.
  void Send(const protocol::Input& input) override;
  bool connected() const override { return true; }
  const protocol::World& world() const override { return world_; }
  const std::deque<protocol::Chat>& chat() const override { return chat_; }
  void KeepChat(const std::deque<protocol::Chat>& /*earlier*/) override {}
  void TellSeen(protocol::Input& /*input*/) const override {}
  const std::optional<protocol::Move>& move() const override { return move_; }
  const protocol::Inventory& inventory() const override { return inventory_; }
  const protocol::Quests& quests() const override { return quests_; }
  const protocol::Guild& guild() const override { return guild_; }
  const protocol::Trade& trade() const override { return trade_; }
  const protocol::Duel& duel() const override { return duel_; }
  const protocol::Party& party() const override { return party_; }
  const protocol::Friends& friends() const override { return friends_; }
  const SeenDrops& drops() const override { return drops_; }
  std::vector<SeenDrops::Taken> TakeTaken() override { return {}; }
  const SeenHarvests& harvests() const override { return harvests_; }
  std::vector<protocol::Event> TakeEvents() override {
    return acts_ ? rehearsal_->TakeEvents() : std::vector<protocol::Event>();
  }
  std::optional<protocol::GuildInvite> TakeInvite() override {
    return std::nullopt;
  }

 private:
  bool Find(std::string_view name);
  /// Finds level ground outside the town, wide enough for a walk and a camera.
  void FindPlace();
  void Become(uint32_t kind);
  /// Makes the character for the content and the land, as it was dressed.
  /// Play() brings it on.
  void Cast();
  /// Makes the spot that the character has walked to the new place.
  void Stay();
  /// Starts a take of the character.
  void Begin();
  bool steered() const { return keys_.x() != 0.0f || keys_.z() != 0.0f; }
  void Act(float seconds);
  /// Seconds that the motion takes, or infinity for one that goes on.
  float Length() const;
  void Step(float seconds);
  /// Walks the creature by the keys, or on a round.
  void Walk(float seconds);
  void Show();
  void ShowCreature();

  Content content_;
  int land_ = 0;
  Terrain terrain_;
  Place place_;
  SkyOverride sky_{.day = 10.0f / 24.0f, .weather = protocol::WEATHER_CLEAR};
  Monster subject_;
  uint32_t id_ = 0;
  std::unique_ptr<Rehearsal> rehearsal_;
  bool acts_ = false;
  protocol::Input keys_;
  /// The character has walked away from where it was put.
  bool strayed_ = false;
  protocol::Motion motion_ = protocol::MOTION_IDLE;
  uint32_t which_ = 0;
  Playing playing_;
  Screening screening_;
  int reached_ = 0;
  /// Idle for a snapshot, which starts the same motion again.
  bool fresh_ = false;
  /// Seconds of the scene since the last snapshot, since Play(), and since the
  /// character was done.
  float due_ = 0.0f;
  float since_ = 0.0f;
  float rested_ = 0.0f;
  /// Seconds until the next snapshot, on the clock of the frames.
  float next_ = 0.0f;
  /// Radians along the round that it walks.
  float around_ = 0.0f;
  std::string problem_;
  protocol::World world_;
  std::deque<protocol::Chat> chat_;
  std::optional<protocol::Move> move_;
  protocol::Inventory inventory_;
  protocol::Quests quests_;
  protocol::Guild guild_;
  protocol::Trade trade_;
  protocol::Duel duel_;
  protocol::Party party_;
  protocol::Friends friends_;
  SeenDrops drops_;
  SeenHarvests harvests_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_VIEWER_H_
