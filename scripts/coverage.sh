#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
build="$root/build-coverage"
report="$build/report"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
    -DCMAKE_CXX_COMPILER="$(xcrun --find clang++)" \
    -DCMAKE_PREFIX_PATH="$(brew --prefix qtbase)" -DDESK_COVERAGE=ON
cmake --build "$build" --parallel

profiles=$(mktemp -d "$build/profiles.XXXXXX")
trap 'rm -rf "$profiles"' EXIT
LLVM_PROFILE_FILE="$profiles/%m-%p.profraw" \
    ctest --test-dir "$build" --no-tests=error --output-on-failure
xcrun llvm-profdata merge -sparse "$profiles"/*.profraw -o "$build/coverage.profdata"

mkdir -p "$report"
set -- "$build/desk_tests" -object "$build/window_tests" \
    -instr-profile "$build/coverage.profdata" -sources "$root/src"
xcrun llvm-cov report "$@" > "$report/summary.txt"
xcrun llvm-cov show -format=html -output-dir="$report" -show-branches=count "$@"
cat "$report/summary.txt"
