#ifndef NANOMMO_COMMON_CONTENT_RECIPES_H_
#define NANOMMO_COMMON_CONTENT_RECIPES_H_

#include <cstdint>
#include <map>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/recipes.pb.h"

namespace nanommo {

/// The recipes by id.
absl::StatusOr<std::map<uint32_t, recipes::Recipe>> ParseRecipes(
    std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_RECIPES_H_
