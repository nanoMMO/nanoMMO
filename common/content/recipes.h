#ifndef NANOMMO_COMMON_CONTENT_RECIPES_H_
#define NANOMMO_COMMON_CONTENT_RECIPES_H_

#include <cstdint>
#include <map>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/recipes.pb.h"

namespace nanommo {

/// The recipes in text format by id, or what's wrong, such as an unknown field,
/// a missing or shared id, no level or time, or a zero count taken or made.
absl::StatusOr<std::map<uint32_t, recipes::Recipe>> ParseRecipes(
    std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_RECIPES_H_
