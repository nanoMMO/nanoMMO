#include "common/content/automatons.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "absl/strings/str_cat.h"

#include "common/content/rig.h"
#include "common/content/skills.h"
#include "common/content/text.h"

namespace nanommo {

namespace {

using automatons::Piece;

std::string ToTheRight(std::string name) {
  if (name.starts_with("Left")) {
    name.replace(0, 4, "Right");
  }
  return name;
}

void Mirror(figures::Offset& offset) { offset.set_x(-offset.x()); }

absl::Status CheckPiece(const Piece& piece, std::string_view whose,
                        const std::set<std::string>& joints) {
  if (!piece.joint().empty() && !joints.contains(piece.joint())) {
    return absl::InvalidArgumentError(
        absl::StrCat(whose, " has a piece on a joint ", piece.joint(),
                     " that it doesn't have"));
  }
  const auto needs = [&](bool met, std::string_view what) {
    return met ? absl::OkStatus()
               : absl::InvalidArgumentError(absl::StrCat(
                     whose, " has a ", Piece::Shape_Name(piece.shape()),
                     " on \"", piece.joint(), "\" that needs ", what));
  };
  const bool long_enough = piece.from().x() != piece.to().x() ||
                           piece.from().y() != piece.to().y() ||
                           piece.from().z() != piece.to().z();
  if (piece.shape() != Piece::BALL && !long_enough) {
    return needs(false, "a length");
  }
  switch (piece.shape()) {
    case Piece::TURNED:
      return needs(piece.radii_size() >= 1, "a radius");
    case Piece::BOWL:
      return needs(piece.radii_size() >= 2 && piece.has_up(),
                   "2 radii and a flat side");
    case Piece::GEAR:
      return needs(piece.radii_size() == 1 && piece.teeth() >= 3,
                   "a radius and 3 teeth");
    case Piece::BALL:
      return needs(piece.size().x() > 0.0f && piece.size().y() > 0.0f &&
                       piece.size().z() > 0.0f,
                   "a size");
    case Piece::BOX:
      return needs(piece.size().x() > 0.0f && piece.size().y() > 0.0f,
                   "a size across");
    case Piece::PLATE:
      return needs(piece.outline_size() >= 3 && piece.size().y() > 0.0f,
                   "a thickness and 3 corners");
    default:
      return needs(false, "a known shape");
  }
}

absl::Status CheckActs(const automatons::Automaton& automaton,
                       std::string_view whose) {
  uint64_t length = 0;
  for (const automatons::Act& act : automaton.acts()) {
    for (const std::string& name : act.moves()) {
      if (FindMove(automaton, name) == nullptr) {
        return absl::InvalidArgumentError(absl::StrCat(
            whose, " has an act of a move ", name, " it doesn't have"));
      }
    }
    for (const float rate : {act.has_starts() ? act.starts() : 1.0f,
                             act.has_ends() ? act.ends() : 1.0f}) {
      if (!(rate >= 0.0f && rate <= 4.0f)) {
        return absl::InvalidArgumentError(
            absl::StrCat(whose, " runs at ", rate,
                         " times its speed, where it can from 0 to 4"));
      }
    }
    if (LengthOf(automaton, act) == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat(whose, " has an act that takes no time"));
    }
    length += LengthOf(automaton, act);
  }
  if (length == 0) {
    return absl::InvalidArgumentError(absl::StrCat(whose, " has no acts"));
  }
  return absl::OkStatus();
}

absl::Status CheckAutomaton(const automatons::Automatons& file,
                            const automatons::Automaton& automaton,
                            const rig::Rig& rig) {
  const std::string whose =
      absl::StrCat("the automaton \"", automaton.name(), "\"");
  constexpr float kMostStand = 3.0f;
  if (!(automaton.stand() >= 0.0f && automaton.stand() <= kMostStand)) {
    return absl::InvalidArgumentError(
        absl::StrCat(whose, " stands ", automaton.stand(),
                     " over the ground, outside [0, ", kMostStand, "]"));
  }
  std::set<std::string> joints = JointNames(rig);
  for (const rig::Joint& joint : automaton.joints()) {
    if (!joint.parent().empty() && !joints.contains(joint.parent())) {
      return absl::InvalidArgumentError(
          absl::StrCat(whose, " has a ", joint.name(), " on a joint ",
                       joint.parent(), " that isn't before it"));
    }
    if (joint.name().empty() || !joints.insert(joint.name()).second ||
        (joint.mirrored() && !joints.insert(ToTheRight(joint.name())).second)) {
      return absl::InvalidArgumentError(absl::StrCat(
          whose, " has two joints called \"", joint.name(), "\", or no name"));
    }
  }
  for (const std::string& name : automaton.sets()) {
    if (std::ranges::find(file.sets(), name, &automatons::Set::name) ==
        file.sets().end()) {
      return absl::InvalidArgumentError(
          absl::StrCat(whose, " wears a set ", name, " that isn't there"));
    }
  }
  for (const Piece& piece : PiecesOf(file, automaton)) {
    if (const absl::Status checked = CheckPiece(piece, whose, joints);
        !checked.ok()) {
      return checked;
    }
  }
  for (const automatons::Spin& spin : automaton.spins()) {
    if (!joints.contains(spin.joint())) {
      return absl::InvalidArgumentError(absl::StrCat(
          whose, " spins a joint ", spin.joint(), " that it doesn't have"));
    }
  }
  const rig::Rig own = RigOf(automaton, rig);
  for (const automatons::Move& move : automaton.moves()) {
    if (const absl::Status checked = CheckMove(move.move(), move.name(), own);
        !checked.ok()) {
      return absl::InvalidArgumentError(
          absl::StrCat("of ", whose, ", ", checked.message()));
    }
  }
  if (!(automaton.ticks() >= 0.0f) ||
      (automaton.ticks() > 0.0f &&
       !(automaton.snap() > 0.0f && automaton.snap() <= 1.0f))) {
    return absl::InvalidArgumentError(absl::StrCat(
        whose, " moves for ", automaton.snap(), " of each of its ",
        automaton.ticks(), " steps a second, where a share is up to 1"));
  }
  return CheckActs(automaton, whose);
}

}  // namespace

absl::StatusOr<automatons::Automatons> ParseAutomatons(std::string_view text) {
  automatons::Automatons file;
  if (const absl::Status parsed = ParseText(text, file); !parsed.ok()) {
    return parsed;
  }
  for (automatons::Automaton& automaton : *file.mutable_automatons()) {
    for (automatons::Move& move : *automaton.mutable_moves()) {
      if (!Unroll(*move.mutable_move())) {
        return absl::InvalidArgumentError(
            absl::StrCat("the move ", move.name(), " of the automaton \"",
                         automaton.name(), "\" repeats more than it has"));
      }
    }
  }
  return file;
}

absl::Status CheckAutomatons(const automatons::Automatons& file,
                             const rig::Rig& rig, const world::World& world) {
  std::set<std::string> names;
  for (const automatons::Automaton& automaton : file.automatons()) {
    if (automaton.name().empty() || !names.insert(automaton.name()).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("an automaton has the name \"", automaton.name(),
                       "\", which is empty or another's"));
    }
    if (const absl::Status checked = CheckAutomaton(file, automaton, rig);
        !checked.ok()) {
      return checked;
    }
  }
  for (const world::Land& land : world.lands()) {
    std::vector<std::string> placed;
    for (const world::Building& building : land.town().buildings()) {
      if (building.has_automaton()) {
        placed.push_back(building.automaton().name());
      }
    }
    for (const castle::Fitting& fitting : land.castle().fittings()) {
      if (fitting.kind() == castle::Fitting::AUTOMATON) {
        placed.push_back(fitting.name());
      }
    }
    for (const std::string& name : placed) {
      if (!names.contains(name)) {
        return absl::InvalidArgumentError(
            absl::StrCat(land.name(), " has an automaton \"", name,
                         "\" that isn't in the automatons file"));
      }
    }
  }
  return absl::OkStatus();
}

const automatons::Automaton* FindAutomaton(const automatons::Automatons& file,
                                           std::string_view name) {
  const auto found =
      std::ranges::find(file.automatons(), name, &automatons::Automaton::name);
  return found == file.automatons().end() ? nullptr : &*found;
}

const automatons::Move* FindMove(const automatons::Automaton& automaton,
                                 std::string_view name) {
  const auto found =
      std::ranges::find(automaton.moves(), name, &automatons::Move::name);
  return found == automaton.moves().end() ? nullptr : &*found;
}

rig::Rig RigOf(const automatons::Automaton& automaton, const rig::Rig& rig) {
  rig::Rig own = rig;
  own.mutable_joints()->MergeFrom(automaton.joints());
  return own;
}

std::vector<Piece> PiecesOf(const automatons::Automatons& file,
                            const automatons::Automaton& automaton) {
  std::vector<Piece> pieces;
  const auto add = [&](const auto& from) {
    for (const Piece& piece : from) {
      pieces.push_back(piece);
      if (!piece.mirrored()) {
        continue;
      }
      Piece& right = pieces.emplace_back(piece);
      right.set_joint(ToTheRight(piece.joint()));
      Mirror(*right.mutable_from());
      Mirror(*right.mutable_to());
      if (right.has_up()) {
        Mirror(*right.mutable_up());
      }
      for (figures::Offset& corner : *right.mutable_outline()) {
        Mirror(corner);
      }
    }
  };
  for (const std::string& name : automaton.sets()) {
    const auto set =
        std::ranges::find(file.sets(), name, &automatons::Set::name);
    if (set != file.sets().end()) {
      add(set->pieces());
    }
  }
  add(automaton.pieces());
  return pieces;
}

uint32_t LengthOf(const automatons::Automaton& automaton,
                  const automatons::Act& act) {
  if (act.ms() > 0) {
    return act.ms();
  }
  uint32_t longest = 0;
  for (const std::string& name : act.moves()) {
    if (const automatons::Move* move = FindMove(automaton, name)) {
      longest = std::max(longest, LengthOf(move->move()));
    }
  }
  return longest;
}

}  // namespace nanommo
