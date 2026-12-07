#!/usr/bin/env bash
# Profiles the §9.1 benchmark with Linux perf (0.1.2 performance pass).
# Usage, on the Linux host (not in the image: perf needs the host kernel):
#   tools/dev/docker.sh cmake -S . -B build-prof -DCMAKE_BUILD_TYPE=Release -DVJP8_BUILD_TESTS=OFF \
#     "-DCMAKE_CXX_FLAGS=-g -fno-omit-frame-pointer"
#   tools/dev/docker.sh cmake --build build-prof --target vjp8_bench --parallel
#   tools/bench/profile.sh build-prof
# Writes build-prof/perf.data and prints the hottest symbols and source lines (inlined code included).
# --user-callchains lets an unprivileged user record call chains (kernel.perf_event_paranoid = 2);
# the reports print flat lists (-g none), and sed rather than head keeps pipefail from seeing SIGPIPE.
set -euo pipefail
cd "$(dirname "$0")/../.."
build="${1:-build-prof}"
exe="$build/tools/bench/vjp8_bench"
[ -x "$exe" ] || { echo "missing $exe: build the vjp8_bench target in $build first" >&2; exit 1; }
command -v perf >/dev/null || { echo "perf not found: on Manjaro, sudo pacman -S perf" >&2; exit 1; }
perf record -F 2999 -g --user-callchains -o "$build/perf.data" "$exe"
echo "== symbols (self time) =="
perf report -i "$build/perf.data" --no-children -g none --sort symbol --stdio --percent-limit 0.5 2>/dev/null | grep -v '^#' | grep -v '^$' | sed -n 1,40p
echo "== source lines (self time, inlined code attributed to its line) =="
perf report -i "$build/perf.data" --no-children -g none --sort srcline --inline --stdio --percent-limit 0.5 2>/dev/null | grep -v '^#' | grep -v '^$' | sed -n 1,60p
