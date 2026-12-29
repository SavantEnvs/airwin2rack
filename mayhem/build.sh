#!/usr/bin/env bash
#
# mayhem/build.sh — build this repo's fuzz harness(es). EDIT per repo.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"

# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# 1) Project (all generated Airwindows effects + base + registry) with sanitizers + DWARF 3.
make -C "$SRC/mayhem" -f Makefile -j"$MAYHEM_JOBS" fuzzlib SRC="$SRC" CXX="$CXX" SANITIZER_FLAGS="$SANITIZER_FLAGS" DEBUG_FLAGS="$DEBUG_FLAGS"

# 2) Harness: fuzzer + standalone reproducer; LSan off at build time.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$SRC/build/fuzz/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$SRC/build/fuzz/standalone_main.o"
$CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS -O1 $LIB_FUZZING_ENGINE -I"$SRC/src" \
    "$SRC/mayhem/fuzz_effects.cpp" "$SRC/build/fuzz/lsan_off.o" "$SRC/build/fuzz/libairwin.a" -o /mayhem/fuzz_effects
$CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -I"$SRC/src" \
    "$SRC/mayhem/fuzz_effects.cpp" "$SRC/build/fuzz/standalone_main.o" "$SRC/build/fuzz/lsan_off.o" "$SRC/build/fuzz/libairwin.a" -o /mayhem/fuzz_effects-standalone

# 2b) JUCE juce_core (from the pre-fetched source) with sanitizers + SanCov: it is the XML parser the
# favorites and state harnesses fuzz. DWARF 3 so backtraces show /opt/toolchains/deps/... paths.
JUCE_SRC=/opt/toolchains/deps/juce-8.0.18-security/src
# No -DNDEBUG: JUCE then defines JUCE_DEBUG and keeps jassert enabled (docs/rules/c.md).
JUCE_DEFS="-DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -DJUCE_STANDALONE_APPLICATION=1 -DJUCE_USE_CURL=0"
JUCE_COV=
[ -z "$SANITIZER_FLAGS" ] || JUCE_COV=-fsanitize=fuzzer-no-link
mkdir -p "$SRC/build/juce"
$CXX -std=c++17 $SANITIZER_FLAGS $JUCE_COV $DEBUG_FLAGS -O1 $JUCE_DEFS -I"$JUCE_SRC/modules" \
    -c "$JUCE_SRC/modules/juce_core/juce_core.cpp" -o "$SRC/build/juce/juce_core.o"
$CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/juce_compilation.cpp" -o "$SRC/build/juce/juce_compilation.o"
for h in fuzz_favorites fuzz_state; do
    $CXX -std=c++17 $SANITIZER_FLAGS $JUCE_COV $DEBUG_FLAGS -O1 $JUCE_DEFS -I"$JUCE_SRC/modules" -I"$SRC/src" \
        $LIB_FUZZING_ENGINE "$SRC/mayhem/$h.cpp" "$SRC/build/fuzz/lsan_off.o" "$SRC/build/fuzz/libairwin.a" \
        "$SRC/build/juce/juce_core.o" "$SRC/build/juce/juce_compilation.o" -ldl -lpthread -lrt -o "/mayhem/$h"
    $CXX -std=c++17 $SANITIZER_FLAGS $JUCE_COV $DEBUG_FLAGS -O1 $JUCE_DEFS -I"$JUCE_SRC/modules" -I"$SRC/src" \
        "$SRC/mayhem/$h.cpp" "$SRC/build/fuzz/standalone_main.o" "$SRC/build/fuzz/lsan_off.o" "$SRC/build/fuzz/libairwin.a" \
        "$SRC/build/juce/juce_core.o" "$SRC/build/juce/juce_compilation.o" -ldl -lpthread -lrt -o "/mayhem/$h-standalone"
done

# 3) Test runner with NORMAL flags (no sanitizers), run by mayhem/test.sh.
make -C "$SRC/mayhem" -f Makefile -j"$MAYHEM_JOBS" test SRC="$SRC" CXX="$CXX" COVERAGE_FLAGS="$COVERAGE_FLAGS"
