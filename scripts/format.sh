#!/bin/sh
# Lays out the C++ files changed since the last commit, staged or not, with
# clang-format and the repository's .clang-format, which sorts their includes
# in the style guide's order too, as CI's lint checks. With --all it lays out
# all the files CI checks. It takes clang-format 18, the version CI pins, from
# CLANG_FORMAT, or from the PATH.
set -eu
cd "$(dirname "$0")/.."

format=${CLANG_FORMAT:-clang-format}
if ! command -v "$format" >/dev/null 2>&1; then
  echo "format.sh: no $format; pip install clang-format==18.1.3, or set CLANG_FORMAT" >&2
  exit 1
fi
case "$("$format" --version)" in
  *" 18."*) ;;
  *) echo "format.sh: CI uses clang-format 18, and $format is another, which can lay out differently" >&2 ;;
esac

# The folders CI's lint stage checks, in the Dockerfile.
folders="server gateway tools/bot client tools/cheat common tools/fuzz tools/cinema
  tools/reinforcement-learning tools/sounds tools/bench/client tools/bench/spiders"

if [ "${1:-}" = --all ]; then
  # shellcheck disable=SC2086
  find $folders \( -name '*.cc' -o -name '*.h' \) -print0 | xargs -0 "$format" -i
else
  # shellcheck disable=SC2086
  git diff --name-only -z --diff-filter=ACMR HEAD -- $folders |
    grep -z -E '\.(cc|h)$' | xargs -0 -r "$format" -i
fi
