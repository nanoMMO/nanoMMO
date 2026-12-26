#include "common/content/figures.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"

#include "common/content/text.h"

namespace nanommo {

namespace {

std::string ToTheRight(std::string bone) {
  if (bone.starts_with("Left")) {
    bone.replace(0, 4, "Right");
  }
  return bone;
}

absl::Status CheckShell(const figures::Part& part) {
  const figures::Shell& shell = part.shell();
  const auto wrong = [&](std::string_view what) {
    return absl::InvalidArgumentError(
        absl::StrCat("a shell on the ", part.bone(), " ", what));
  };
  if (shell.rings_size() < 2) {
    return wrong("needs two rings");
  }
  for (const figures::Ring& ring : shell.rings()) {
    if (ring.width() <= 0.0f || ring.depth() < 0.0f) {
      return wrong("has a ring without a width");
    }
    if (ring.share() < 0.0f || ring.share() > 1.0f ||
        (ring.share() > 0.0f && ring.with().empty())) {
      return wrong("shares a ring with no joint, or by more than all of it");
    }
  }
  const auto last = static_cast<float>(shell.rings_size() - 1);
  for (const figures::Strap& strap : shell.straps()) {
    if (std::min(strap.from_ring(), strap.to_ring()) < 0.0f ||
        std::max(strap.from_ring(), strap.to_ring()) > last) {
      return wrong("has a strap past its rings");
    }
    if (strap.width() <= 0.0f && strap.studs() == 0) {
      return wrong("has a strap without a width");
    }
  }
  return absl::OkStatus();
}

absl::Status CheckSheet(const figures::Part& part) {
  const figures::Sheet& sheet = part.sheet();
  const auto wrong = [&part](std::string_view what) {
    return absl::InvalidArgumentError(
        absl::StrCat("a sheet on the ", part.bone(), " ", what));
  };
  if (sheet.facets().empty()) {
    return wrong("has no facets");
  }
  if (std::ranges::any_of(sheet.facets(), [](const figures::Facet& facet) {
        return facet.corners_size() < 3;
      })) {
    return wrong("has a facet with fewer than three corners");
  }
  if (sheet.ink() != 0 &&
      (sheet.line() <= 0.0f || sheet.spacing() <= sheet.line())) {
    return wrong("has lines without a width, or wider than their spacing");
  }
  if (sheet.sheer() < 0.0f || sheet.sheer() > 1.0f) {
    return wrong("has a sheer outside of 0 to 1");
  }
  return absl::OkStatus();
}

absl::Status CheckPlumes(const figures::Part& part) {
  const figures::Plumes& plumes = part.plumes();
  const auto wrong = [&part](std::string_view what) {
    return absl::InvalidArgumentError(
        absl::StrCat("a row of feathers on the ", part.bone(), " ", what));
  };
  if (plumes.roots_size() < 2 || plumes.count() == 0) {
    return wrong("needs two roots and a count");
  }
  const auto length = [](const figures::Offset& offset) {
    return std::hypot(offset.x(), offset.y(), offset.z());
  };
  if (std::ranges::any_of(
          plumes.roots(), [&](const figures::Plumes::Root& root) {
            return length(root.tip()) <= 0.0f || root.width() <= 0.0f;
          })) {
    return wrong("has a root without a tip or a width");
  }
  if (length(plumes.up()) <= 0.0f) {
    return wrong("has no upper side");
  }
  if (plumes.sheer() < 0.0f || plumes.sheer() > 1.0f) {
    return wrong("has a sheer outside of 0 to 1");
  }
  return absl::OkStatus();
}

}  // namespace

absl::Status CheckPart(const figures::Part& part) {
  if (part.bone().empty()) {
    return absl::InvalidArgumentError("a part has no bone to move with");
  }
  const std::string& bone = part.bone();
  switch (part.shape()) {
    case figures::Part::SHAPE_LIMB:
      if (part.to().empty() || part.start_radius() <= 0.0f ||
          part.end_radius() <= 0.0f) {
        return absl::InvalidArgumentError(absl::StrCat(
            "a limb on the ", bone, " needs an end, and a radius at each"));
      }
      return absl::OkStatus();
    case figures::Part::SHAPE_BALL:
    case figures::Part::SHAPE_SKULL:
      if (part.size().x() <= 0.0f || part.size().y() <= 0.0f ||
          part.size().z() <= 0.0f) {
        return absl::InvalidArgumentError(absl::StrCat(
            part.shape() == figures::Part::SHAPE_BALL ? "a ball" : "a skull",
            " on the ", bone, " needs a size each way"));
      }
      return absl::OkStatus();
    case figures::Part::SHAPE_SHELL:
      return CheckShell(part);
    case figures::Part::SHAPE_SHEET:
      return CheckSheet(part);
    case figures::Part::SHAPE_PLUMES:
      return CheckPlumes(part);
    default:
      return absl::InvalidArgumentError(
          absl::StrCat("a part on the ", bone, " has no shape"));
  }
}

absl::StatusOr<figures::Figures> ParseFigures(std::string_view text) {
  figures::Figures file;
  const absl::Status parsed = ParseText(text, file);
  if (!parsed.ok()) {
    return parsed;
  }
  for (const figures::Part& part : file.body()) {
    const absl::Status checked = CheckPart(part);
    if (!checked.ok()) {
      return checked;
    }
  }
  for (const figures::Hair& hair : file.hairs()) {
    for (const figures::Part& part : hair.parts()) {
      const absl::Status checked = CheckPart(part);
      if (!checked.ok()) {
        return absl::InvalidArgumentError(
            absl::StrCat("a way to wear the hair: ", checked.message()));
      }
    }
  }
  if (const figures::Head& head = file.head(); file.has_head()) {
    if (std::min({head.width(), head.jaw(), head.top(), head.chin(),
                  head.face(), head.back(), head.nape()}) <= 0.0f ||
        std::min(head.flat_top(), head.flat_face()) < 1.0f ||
        (head.flat_chin() > 0.0f && head.flat_chin() < 1.0f)) {
      return absl::InvalidArgumentError(
          "the head needs each of its sizes, and exponents from 1");
    }
  }
  for (const figures::Preset& preset : file.presets()) {
    if (std::cmp_greater_equal(preset.skin(), file.skins_size()) ||
        std::cmp_greater_equal(preset.hair_color(), file.hair_colors_size()) ||
        std::cmp_greater_equal(preset.hair(), file.hairs_size())) {
      return absl::InvalidArgumentError(
          "a preset has a skin, a hair or a hair color past the end of its "
          "list");
    }
  }
  return file;
}

Features FeaturesOf(const figures::Figures& figures, uint32_t id) {
  // Multiplicative hash, which spreads consecutive ids.
  const uint32_t mixed = id * 2654435761u;
  auto pick = [&](int count, int byte) {
    return static_cast<int>((mixed >> (8 * byte)) % count);
  };
  Features features;
  if (!figures.skins().empty()) {
    const int skins = figures.skins_by_id() > 0
                          ? std::min(static_cast<int>(figures.skins_by_id()),
                                     figures.skins_size())
                          : figures.skins_size();
    features.skin = figures.skins(pick(skins, 1));
  }
  if (!figures.hair_colors().empty()) {
    features.hair_color =
        figures.hair_colors(pick(figures.hair_colors_size(), 2));
  }
  if (!figures.hairs().empty()) {
    features.hair = pick(figures.hairs_size(), 3);
  }
  return features;
}

std::vector<figures::Part> Unfold(
    const google::protobuf::RepeatedPtrField<figures::Part>& parts) {
  std::vector<figures::Part> unfolded;
  for (const figures::Part& part : parts) {
    unfolded.push_back(part);
    if (!part.mirrored()) {
      continue;
    }
    figures::Part right = part;
    right.set_bone(ToTheRight(part.bone()));
    right.set_from(ToTheRight(part.from()));
    right.set_to(ToTheRight(part.to()));
    right.mutable_from_offset()->set_x(-part.from_offset().x());
    right.mutable_to_offset()->set_x(-part.to_offset().x());
    if (part.has_shell()) {
      figures::Shell& shell = *right.mutable_shell();
      if (shell.has_facing()) {
        shell.mutable_facing()->set_x(-shell.facing().x());
      }
      for (figures::Ring& ring : *shell.mutable_rings()) {
        ring.set_bone(ToTheRight(ring.bone()));
        ring.set_with(ToTheRight(ring.with()));
        ring.mutable_at()->set_x(-ring.at().x());
      }
    }
    if (part.has_sheet()) {
      for (figures::Facet& facet : *right.mutable_sheet()->mutable_facets()) {
        for (figures::Offset& corner : *facet.mutable_corners()) {
          corner.set_x(-corner.x());
        }
        // The first edge stays first, for the lines.
        std::swap(*facet.mutable_corners(0), *facet.mutable_corners(1));
        std::reverse(facet.mutable_corners()->begin() + 2,
                     facet.mutable_corners()->end());
      }
    }
    if (part.has_plumes()) {
      figures::Plumes& plumes = *right.mutable_plumes();
      plumes.mutable_up()->set_x(-plumes.up().x());
      for (figures::Plumes::Root& root : *plumes.mutable_roots()) {
        root.set_bone(ToTheRight(root.bone()));
        for (figures::Offset* offset :
             {root.mutable_at(), root.mutable_tip(), root.mutable_bend()}) {
          offset->set_x(-offset->x());
        }
      }
    }
    unfolded.push_back(right);
  }
  return unfolded;
}

}  // namespace nanommo
