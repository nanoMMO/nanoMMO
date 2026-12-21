#!/bin/sh
set -eu

xvfb-run --auto-servernum ctest --preset coverage
llvm-profdata merge -o build-coverage/tests.profdata build-coverage/profiles/*.profraw

set -- -instr-profile build-coverage/tests.profdata \
  -ignore-filename-regex '_deps|_test\.cc|\.pb\.'
# The programs too, for code that no test reaches to count at zero.
for binary in build-coverage/bin/nanommo_*; do
  set -- "$@" -object "$binary"
done
# llvm-cov warns of thousands of mismatched functions, inline ones that Clang hashes as 0.

# The trend goes on from the history.
find /coverage -mindepth 1 -maxdepth 1 ! -name history.json -exec rm -rf {} +
llvm-cov show "$@" -format html -output-dir /coverage/files \
  -show-line-counts-or-regions -project-title nanoMMO
llvm-cov report "$@"
llvm-cov export "$@" -summary-only > /coverage/summary.json
python3 scripts/coverage/report.py /coverage \
  "$(llvm-cov --version | grep -o 'LLVM version [0-9.]*')"
# llvm-cov's folders shut out other users, such as the one CI uploads the pages as.
chmod -R a+rX /coverage
