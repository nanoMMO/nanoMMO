#!/bin/sh
# Formats the C++ files changed since the last commit, or with --all the ones CI checks.
# CI pins clang-format 18, from CLANG_FORMAT or the PATH.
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
