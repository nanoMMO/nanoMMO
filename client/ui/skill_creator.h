#ifndef NANOMMO_CLIENT_UI_SKILL_CREATOR_H_
#define NANOMMO_CLIENT_UI_SKILL_CREATOR_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include <imgui.h>

#include "client/render/renderer.h"
#include "client/render/skill_preview.h"
#include "client/ui/game_menu.h"
#include "client/ui/hotbar.h"
#include "common/content/content.h"
#include "common/content/made.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Such as "Fire Bolt of Reach", in English, since the server takes only the
/// letters A to Z and at most 20 of them. Leaves out the element if it doesn't
/// fit.
std::string SuggestedName(const skills::Part& shape,
                          const skills::Part& element,
                          const skills::Part* modifier);

/// Page of the Skills tab that joins moves into a skill, or a shape, an element
/// and a modifier into a spell.
///
/// ```
///  +-------------------------------+  name, damage, cooldown
///  |  the player tries the skill   |  the six moves, or the shape
///  |  on a skeleton, SkillPreview  |  the element, a modifier for a spell
///  +-------------------------------+  a name to type
///   Slash > Spin > Slam >  .  > .     Create   Back
/// ```
class SkillCreator {
 public:
  /// skills must outlive the creator, and may be read again in place.
  explicit SkillCreator(const SkillTable& skills) : skills_(&skills) {}

  void Open() { open_ = true; }
  bool open() const { return open_; }
  void Close() { open_ = false; }

  void Add(uint32_t beat);
  void TakeOut(int step);
  void set_element(uint32_t part);
  /// A spell starts as the first shape and element of the file.
  void set_spell(bool spell);
  void set_shape(uint32_t part) { shape_ = part; }
  void set_modifier(uint32_t part) { modifier_ = part; }
  /// Skill id of what is picked, or 0 without a move.
  uint32_t picked() const;

  /// Whether the server would take the parts of it.
  bool Works() const;

  /// Renders the preview to a texture. Call it before the frame.
  void Render(const Renderer& renderer, const Content& content);

  std::optional<protocol::Design> BuildPage(const MenuPage& page, int level,
                                            const Hotbar& hotbar,
                                            const protocol::World& world);

 private:
  const Composed* Look() const;
  /// The skill that the picks make, or nullptr.
  const skills::Skill* Made() const;
  std::string Suggested() const;
  protocol::Design Ask() const;
  void DrawStage(const MenuPage& page) const;
  void BuildStrip(const MenuPage& page, const Composed* composed);
  /// Returns the lower end of what it draws, like the other parts below.
  float DrawFront(const MenuPage& page, const protocol::World& world) const;
  float BuildKinds(ImVec2 at);
  float BuildMoves(const MenuPage& page, int level);
  float BuildParts(const MenuPage& page, const char* title,
                   skills::Part::Kind kind, int level, uint32_t& picked,
                   bool optional);

  const SkillTable* skills_;
  bool open_ = false;
  /// Has the element of the spell as well.
  MadeRecipe recipe_;
  bool spell_ = false;
  uint32_t shape_ = 0;
  uint32_t modifier_ = 0;
  /// Empty for the name of the composed skill.
  std::array<char, 21> name_{};
  /// Made when the page opens, in 20 ms, and again after a hot reload.
  std::optional<SkillPreview> preview_;
  const MadeSkills* previewed_ = nullptr;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SKILL_CREATOR_H_
