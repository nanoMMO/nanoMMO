#!/bin/sh
set -eu

xvfb-run --auto-servernum ctest --preset coverage
llvm-profdata merge -o build-coverage/tests.profdata build-coverage/profiles/*.profraw

set -- -instr-profile build-coverage/tests.profdata \
  -ignore-filename-regex '_deps|_test\.cc|\.pb\.'
# Include the programs, so that code without tests counts as uncovered.
for binary in build-coverage/bin/nanommo_*; do
  set -- "$@" -object "$binary"
done

# Keep the history for the trend.
find /coverage -mindepth 1 -maxdepth 1 ! -name history.json -exec rm -rf {} +
# Warnings about mismatched functions are harmless. Clang hashes inline ones as 0.
llvm-cov show "$@" -format html -output-dir /coverage/files \
  -show-line-counts-or-regions -project-title nanoMMO
llvm-cov report "$@"
llvm-cov export "$@" -summary-only > /coverage/summary.json
python3 scripts/coverage/report.py /coverage \
  "$(llvm-cov --version | grep -o 'LLVM version [0-9.]*')"
# llvm-cov creates folders without access for others, and CI uploads as another user.
chmod -R a+rX /coverage
