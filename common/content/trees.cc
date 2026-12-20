#include "common/content/trees.h"

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "absl/strings/str_cat.h"

namespace nanommo {

namespace {

// The first fir, broad-leaved tree and decoration of each kind, which a part
// one leaves out comes from. The fir is the one the Meadows' square had
// first, a Christmas tree, with its bulbs, baubles, star and presents.
world::Fir FirstFir() {
  world::Fir fir;
  fir.set_height(6.5f);
  fir.set_radius(2.2f);
  fir.set_tiers(5);
  fir.set_boughs(9);
  fir.set_bare(0.7f);
  fir.set_needles(0x2F5E3AFF);
  fir.set_trunk(0x5C4130FF);
  return fir;
}

world::Broadleaf FirstBroadleaf() {
  world::Broadleaf broadleaf;
  broadleaf.set_height(5.0f);
  return broadleaf;
}

world::Decoration First(world::Decoration::KindCase kind) {
  world::Decoration first;
  switch (kind) {
    case world::Decoration::kStar:
      first.mutable_star()->set_color(0xF2C94CFF);
      first.mutable_star()->set_size(0.5f);
      break;
    case world::Decoration::kLights: {
      world::Lights& lights = *first.mutable_lights();
      lights.set_bulbs(2);
      for (const uint32_t color :
           {0xFF3B30FFu, 0xFFC83CFFu, 0x3C8CFFFFu, 0x46D26EFFu, 0xFF7AD9FFu}) {
        lights.add_colors(color);
      }
      break;
    }
    case world::Decoration::kBaubles: {
      world::Baubles& baubles = *first.mutable_baubles();
      baubles.set_size(0.12f);
      for (const uint32_t color : {0xB8282EFFu, 0xD9B44AFFu, 0xC9D3E0FFu}) {
        baubles.add_colors(color);
      }
      break;
    }
    case world::Decoration::kPresents: {
      world::Presents& presents = *first.mutable_presents();
      presents.set_count(5);
      for (const uint32_t paper :
           {0xB8382EFFu, 0x2C6E49FFu, 0x2C4C9AFFu, 0xEDE3CBFFu}) {
        presents.add_paper(paper);
      }
      presents.set_ribbon(0xF2C94CFF);
      break;
    }
    case world::Decoration::KIND_NOT_SET:
      break;
  }
  return first;
}

// Puts the parts `over` gives of its kind in place of `under`'s, which is of
// the same kind, colours of its own taking the place of all of `under`'s.
void Over(world::Decoration& under, const world::Decoration& over) {
  switch (over.kind_case()) {
    case world::Decoration::kStar:
      under.mutable_star()->MergeFrom(over.star());
      break;
    case world::Decoration::kLights:
      if (over.lights().colors_size() > 0) {
        under.mutable_lights()->clear_colors();
      }
      under.mutable_lights()->MergeFrom(over.lights());
      break;
    case world::Decoration::kBaubles:
      if (over.baubles().colors_size() > 0) {
        under.mutable_baubles()->clear_colors();
      }
      under.mutable_baubles()->MergeFrom(over.baubles());
      break;
    case world::Decoration::kPresents:
      if (over.presents().paper_size() > 0) {
        under.mutable_presents()->clear_paper();
      }
      under.mutable_presents()->MergeFrom(over.presents());
      break;
    case world::Decoration::KIND_NOT_SET:
      break;
  }
}

// The shape of a tree or a wild one, which have the same oneof, with the
// species' under the parts it gives of its own, or the defaults' under them.
template <typename Planted>
void FillShape(Planted& planted, const world::Species* species) {
  if (species != nullptr && species->has_fir()) {
    world::Fir fir = species->fir();
    fir.MergeFrom(planted.fir());
    *planted.mutable_fir() = std::move(fir);
  } else if (species != nullptr && species->has_broadleaf()) {
    world::Broadleaf broadleaf = species->broadleaf();
    broadleaf.MergeFrom(planted.broadleaf());
    *planted.mutable_broadleaf() = std::move(broadleaf);
  }
}

absl::Status Between(std::string_view what, std::string_view field,
                     uint32_t count, uint32_t least, uint32_t most) {
  if (count < least || count > most) {
    return absl::InvalidArgumentError(
        absl::StrCat(what, " has ", count, " ", field, ", where its kind has ",
                     least, " to ", most));
  }
  return absl::OkStatus();
}

absl::Status Above(std::string_view what, std::string_view field, float value) {
  if (!(value > 0.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat(what, " has a ", field, " of ", value,
                     ", which needs to be above zero"));
  }
  return absl::OkStatus();
}

absl::Status FirstWrong(std::initializer_list<absl::Status> statuses) {
  for (const absl::Status& status : statuses) {
    if (!status.ok()) {
      return status;
    }
  }
  return absl::OkStatus();
}

// What's wrong with a filled fir or broad-leaved tree.
absl::Status CheckShape(const world::Fir& fir, std::string_view what) {
  if (fir.bare() < 0.0f || fir.bare() >= fir.height()) {
    return absl::InvalidArgumentError(
        absl::StrCat(what, " has a bare trunk of ", fir.bare(),
                     " m, which needs to be from 0 to below its height, ",
                     fir.height(), " m"));
  }
  return FirstWrong({Above(what, "height", fir.height()),
                     Above(what, "radius", fir.radius()),
                     Between(what, "tiers", fir.tiers(), 2, 12),
                     Between(what, "boughs", fir.boughs(), 4, 16)});
}

absl::Status CheckShape(const world::Broadleaf& broadleaf,
                        std::string_view what) {
  return Above(what, "height", broadleaf.height());
}

template <typename Planted>
absl::Status CheckFilledShape(const Planted& filled, std::string_view what) {
  return filled.has_fir() ? CheckShape(filled.fir(), what)
                          : CheckShape(filled.broadleaf(), what);
}

// What's wrong with a decoration with its defaults filled in.
absl::Status CheckDecoration(const world::Decoration& filled,
                             std::string_view what) {
  switch (filled.kind_case()) {
    case world::Decoration::kStar:
      return Above(what, "size", filled.star().size());
    case world::Decoration::kLights:
      return FirstWrong(
          {Between(what, "bulbs", filled.lights().bulbs(), 1, 4),
           Between(what, "colors",
                   static_cast<uint32_t>(filled.lights().colors_size()), 1,
                   16)});
    case world::Decoration::kBaubles:
      return FirstWrong(
          {Above(what, "size", filled.baubles().size()),
           Between(what, "colors",
                   static_cast<uint32_t>(filled.baubles().colors_size()), 1,
                   16)});
    case world::Decoration::kPresents:
      return FirstWrong(
          {Between(what, "count", filled.presents().count(), 1, 12),
           Between(what, "paper",
                   static_cast<uint32_t>(filled.presents().paper_size()), 1,
                   16)});
    case world::Decoration::KIND_NOT_SET:
      break;
  }
  return absl::InvalidArgumentError(absl::StrCat(
      what, " is of no kind, where it needs one, such as a star or lights"));
}

std::string_view KindName(world::Decoration::KindCase kind) {
  switch (kind) {
    case world::Decoration::kStar:
      return "a star";
    case world::Decoration::kLights:
      return "lights";
    case world::Decoration::kBaubles:
      return "baubles";
    case world::Decoration::kPresents:
      return "presents";
    case world::Decoration::KIND_NOT_SET:
      break;
  }
  return "nothing";
}

template <typename Planted>
std::string_view ShapeName(const Planted& planted) {
  return planted.has_fir() ? "a fir" : "a broad-leaved tree";
}

// The world's species and decorations by their names.
struct Names {
  std::map<std::string, const world::Species*, std::less<>> species;
  std::map<std::string, const world::Decoration*, std::less<>> decorations;

  explicit Names(const world::World& world) {
    for (const world::Species& kind : world.species()) {
      species.emplace(kind.name(), &kind);
    }
    for (const world::Decoration& decoration : world.decorations()) {
      decorations.emplace(decoration.name(), &decoration);
    }
  }

  const world::Species* Species(std::string_view name) const {
    const auto found = species.find(name);
    return found == species.end() ? nullptr : found->second;
  }

  const world::Decoration* Decoration(std::string_view name) const {
    const auto found = decorations.find(name);
    return found == decorations.end() ? nullptr : found->second;
  }
};

// What's wrong with the species a tree or a wild one names, and the shape it
// gives of its own.
template <typename Planted>
absl::Status CheckSpecies(const Names& names, const Planted& planted,
                          std::string_view what) {
  const world::Species* species = names.Species(planted.species());
  if (species == nullptr) {
    return absl::InvalidArgumentError(
        absl::StrCat(what, " is of the species \"", planted.species(),
                     "\", which isn't in the file"));
  }
  // The oneofs' cases are their field numbers, which differ from one message
  // to the next, so the shapes are compared by which one each has.
  if ((planted.has_fir() && !species->has_fir()) ||
      (planted.has_broadleaf() && !species->has_broadleaf())) {
    return absl::InvalidArgumentError(absl::StrCat(
        what, " gives a shape of ", ShapeName(planted), ", where its species, ",
        species->name(), ", is ", ShapeName(*species)));
  }
  return absl::OkStatus();
}

absl::Status CheckWild(
    const Names& names,
    const google::protobuf::RepeatedPtrField<world::Wild>& wild,
    std::string_view where) {
  for (const world::Wild& grows : wild) {
    const std::string what = absl::StrCat(where, "'s wild ", grows.species());
    if (const absl::Status species = CheckSpecies(names, grows, what);
        !species.ok()) {
      return species;
    }
    if (grows.weight() == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat(what, " has a weight of 0, which needs to be more"));
    }
    world::Wild named = grows;
    FillShape(named, names.Species(grows.species()));
    if (const absl::Status shape = CheckFilledShape(Filled(named), what);
        !shape.ok()) {
      return shape;
    }
  }
  return absl::OkStatus();
}

absl::Status CheckLandNames(const Names& names, const world::Land& land,
                            std::string_view where) {
  if (const absl::Status wild = CheckWild(names, land.wild(), where);
      !wild.ok()) {
    return wild;
  }
  if (const absl::Status wild = CheckWild(names, land.old_wood().wild(),
                                          absl::StrCat(where, "'s old wood"));
      !wild.ok()) {
    return wild;
  }
  for (const world::Building& building : land.town().buildings()) {
    const std::string what = absl::StrCat(where, "'s building at ",
                                          building.x(), ", ", building.z());
    if (building.has_tree()) {
      if (const absl::Status species =
              CheckSpecies(names, building.tree(), what);
          !species.ok()) {
        return species;
      }
      world::Tree named = building.tree();
      FillShape(named, names.Species(named.species()));
      if (const absl::Status shape = CheckFilledShape(Filled(named), what);
          !shape.ok()) {
        return shape;
      }
    }
    for (const world::Decoration& decoration : building.decorations()) {
      if (decoration.name().empty()) {
        if (decoration.kind_case() == world::Decoration::KIND_NOT_SET) {
          return absl::InvalidArgumentError(absl::StrCat(
              what, " wears a decoration without a name or a kind of its own"));
        }
        continue;
      }
      const world::Decoration* named = names.Decoration(decoration.name());
      if (named == nullptr) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " wears \"", decoration.name(),
                         "\", which isn't a decoration in the file"));
      }
      if (decoration.kind_case() != world::Decoration::KIND_NOT_SET &&
          decoration.kind_case() != named->kind_case()) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " wears ", decoration.name(), " as ",
                         KindName(decoration.kind_case()), ", where it is ",
                         KindName(named->kind_case())));
      }
    }
  }
  return absl::OkStatus();
}

}  // namespace

world::Fir Filled(const world::Fir& fir) {
  world::Fir filled = FirstFir();
  filled.MergeFrom(fir);
  return filled;
}

world::Broadleaf Filled(const world::Broadleaf& broadleaf) {
  world::Broadleaf filled = FirstBroadleaf();
  filled.MergeFrom(broadleaf);
  return filled;
}

world::Decoration Filled(const world::Decoration& decoration) {
  world::Decoration filled = First(decoration.kind_case());
  filled.set_name(decoration.name());
  Over(filled, decoration);
  return filled;
}

world::Tree Filled(const world::Tree& tree) {
  world::Tree filled = tree;
  if (tree.has_fir()) {
    *filled.mutable_fir() = Filled(tree.fir());
  } else {
    *filled.mutable_broadleaf() = Filled(tree.broadleaf());
  }
  return filled;
}

world::Wild Filled(const world::Wild& wild) {
  world::Wild filled = wild;
  if (wild.has_fir()) {
    *filled.mutable_fir() = Filled(wild.fir());
  } else {
    *filled.mutable_broadleaf() = Filled(wild.broadleaf());
  }
  return filled;
}

absl::Status CheckTrees(const world::World& world) {
  std::set<std::string, std::less<>> seen;
  for (const world::Species& species : world.species()) {
    if (species.name().empty() || !seen.insert(species.name()).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("a species has the name \"", species.name(),
                       "\", which is empty or another's"));
    }
    const std::string what = absl::StrCat("the species ", species.name());
    if (species.shape_case() == world::Species::SHAPE_NOT_SET) {
      return absl::InvalidArgumentError(absl::StrCat(
          what, " is of no shape, where it needs one, a fir or a broadleaf"));
    }
    const absl::Status shape =
        species.has_fir() ? CheckShape(Filled(species.fir()), what)
                          : CheckShape(Filled(species.broadleaf()), what);
    if (!shape.ok()) {
      return shape;
    }
  }
  seen.clear();
  for (const world::Decoration& decoration : world.decorations()) {
    if (decoration.name().empty() || !seen.insert(decoration.name()).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("a decoration has the name \"", decoration.name(),
                       "\", which is empty or another's"));
    }
    if (const absl::Status checked =
            CheckDecoration(Filled(decoration),
                            absl::StrCat("the decoration ", decoration.name()));
        !checked.ok()) {
      return checked;
    }
  }
  const Names names(world);
  if (const absl::Status defaults =
          CheckLandNames(names, world.defaults(), "the defaults");
      !defaults.ok()) {
    return defaults;
  }
  for (const world::Land& land : world.lands()) {
    if (const absl::Status checked = CheckLandNames(names, land, land.name());
        !checked.ok()) {
      return checked;
    }
  }
  return absl::OkStatus();
}

absl::Status CheckDecorations(const world::Building& filled,
                              std::string_view what) {
  std::set<int> kinds;
  for (const world::Decoration& decoration : filled.decorations()) {
    const world::Decoration full = Filled(decoration);
    const std::string named =
        decoration.name().empty()
            ? absl::StrCat(what, "'s own ", KindName(full.kind_case()))
            : absl::StrCat(what, "'s ", decoration.name());
    if (const absl::Status checked = CheckDecoration(full, named);
        !checked.ok()) {
      return checked;
    }
    if (!kinds.insert(static_cast<int>(full.kind_case())).second) {
      return absl::InvalidArgumentError(
          absl::StrCat(what, " wears ", KindName(full.kind_case()),
                       " twice, where it can wear one of each kind"));
    }
    if ((full.has_lights() || full.has_baubles()) &&
        !(filled.has_tree() && filled.tree().has_fir())) {
      return absl::InvalidArgumentError(
          absl::StrCat(what, " wears ", KindName(full.kind_case()),
                       ", which hang on a fir's boughs"));
    }
  }
  return absl::OkStatus();
}

void Named(const world::World& world, world::Land& land) {
  const Names names(world);
  const auto wild =
      [&names](google::protobuf::RepeatedPtrField<world::Wild>& all) {
        for (world::Wild& grows : all) {
          FillShape(grows, names.Species(grows.species()));
        }
      };
  wild(*land.mutable_wild());
  wild(*land.mutable_old_wood()->mutable_wild());
  for (world::Building& building : *land.mutable_town()->mutable_buildings()) {
    if (building.has_tree()) {
      FillShape(*building.mutable_tree(),
                names.Species(building.tree().species()));
    }
    for (world::Decoration& decoration : *building.mutable_decorations()) {
      const world::Decoration* named = names.Decoration(decoration.name());
      if (named != nullptr) {
        world::Decoration under = *named;
        Over(under, decoration);
        decoration = std::move(under);
      }
    }
  }
}

}  // namespace nanommo
