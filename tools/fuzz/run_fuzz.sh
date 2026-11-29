#!/bin/bash
# NoiZee ToyZ fuzz test for THIS plugin (generated from the SynTHBloK project, Nov 2026). Linux, clang + AddressSanitizer +
# UBSan: builds the plugin, builds tools/fuzz/fuzz.cpp and gives every module thousands of random actions (knobs, 0-16
# channel inputs, NaN / Inf, sample-rate jumps, reset / randomize / bypass, save + load). Exit 1 if a module fails.
#   RACK_DIR=<Rack SDK lin-x64> bash tools/fuzz/run_fuzz.sh [samples per module = 100000] [seed]
set -u
cd "$(dirname "$0")/../.." || exit 1
ROOT=$(pwd)
: "${RACK_DIR:?set RACK_DIR to the Rack SDK}"
SAMPLES=${1:-100000}; SEED=${2:-$RANDOM$RANDOM}
SAN="-fsanitize=address,undefined -fno-omit-frame-pointer -g -O1"
mkdir -p fuzz-logs
# one shared sanitizer runtime: drop Rack's static libstdc++ / libgcc (and the GCC-only -fno-gnu-unique) from the SDK copy
export CC=clang CXX=clang++
sed -i 's/[[:space:]]*-static-libstdc++//g; s/[[:space:]]*-static-libgcc//g; s/[[:space:]]*-fno-gnu-unique//g' "$RACK_DIR/plugin.mk"
# (Nov 29 2026) refresh the package list first: on a fresh runner image a stale list made this install fail silently
if [ -n "${CI:-}" ]; then sudo apt-get update -qq > /dev/null 2>&1; sudo apt-get install -y -qq libjack-jackd2-dev libpulse-dev libasound2-dev > /dev/null 2>&1 \
  || { echo "STOPPED: could not install the jack / pulse / alsa dev packages"; exit 1; }; fi
clang++ -std=c++11 -Wno-deprecated-declarations $SAN -march=nehalem -I"$RACK_DIR/include" -I"$RACK_DIR/dep/include" tools/fuzz/fuzz.cpp \
  -L"$RACK_DIR" -Wl,-rpath,"$RACK_DIR" -lRack -Wl,--allow-shlib-undefined -ljack -lpulse-simple -lpulse -lasound -ldl -pthread \
  -o fuzz-logs/fuzz 2>&1 | tail -20
[ -x fuzz-logs/fuzz ] || { echo "STOPPED: fuzz harness did not build"; exit 1; }
make clean > /dev/null 2>&1
make -j"$(nproc)" EXTRA_FLAGS="$SAN" EXTRA_LDFLAGS="$SAN" > fuzz-logs/build.log 2>&1 || { grep -E 'error' fuzz-logs/build.log | head -20; echo "STOPPED: plugin build failed"; exit 1; }
export ASAN_OPTIONS="abort_on_error=1:halt_on_error=1:detect_leaks=0:alloc_dealloc_mismatch=0:detect_stack_use_after_return=1:symbolize=1"
export UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1:report_error_type=1:suppressions=$ROOT/tools/fuzz/ubsan.supp"
./fuzz-logs/fuzz "$ROOT" "$SAMPLES" "$SEED" > fuzz-logs/fuzz.out 2> fuzz-logs/fuzz.err; rc=$?
cat fuzz-logs/fuzz.out
[ $rc -eq 0 ] || grep -E -B2 -A25 'ERROR: |runtime error|TIMEOUT|NaN/Inf|C\+\+ exception|terminate called|last actions' fuzz-logs/fuzz.err | head -80
exit $rc
