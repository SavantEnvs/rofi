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

MESON_OPTS=(-Dwayland=disabled -Dxcb=enabled -Dimdkit=false -Db_lto=false -Dbuildtype=plain)

# 1) Sanitized + coverage-instrumented build of rofi itself. rofi ships no library: the harnesses
#    link the objects meson compiles for the rofi executable (as upstream's test/ executables do via
#    extract_objects), so the fuzzed code carries $SANITIZER_FLAGS, SanCov and DWARF 3.
FUZZ_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
if [ ! -f build-fuzz/build.ninja ]; then
  meson setup build-fuzz "${MESON_OPTS[@]}" -Dcheck=disabled \
    -Dc_args="$FUZZ_CFLAGS" -Dc_link_args="$SANITIZER_FLAGS"
else
  meson configure build-fuzz -Dc_args="$FUZZ_CFLAGS" -Dc_link_args="$SANITIZER_FLAGS"
fi
ninja -C build-fuzz -j"$MAYHEM_JOBS" rofi

O=build-fuzz/rofi.p
INC=(-I"$SRC/build-fuzz" -I"$SRC/include" -I"$SRC/build-fuzz/rofi.p" -I"$SRC/lexer"
     -I"$SRC/subprojects/libgwater/xcb"
     -I"$SRC/subprojects/libnkutils/core/include" -I"$SRC/subprojects/libnkutils/bindings/include"
     -I"$SRC/build-fuzz/subprojects/libnkutils" -I"$SRC/build-fuzz/subprojects/libnkutils/core")
PKGS="libstartup-notification-1.0 xcb glib-2.0 gmodule-2.0 gio-unix-2.0 cairo pango pangocairo xkbcommon gdk-pixbuf-2.0"
read -r -a PKG_CFLAGS <<<"$(pkg-config --cflags $PKGS)"
read -r -a PKG_LIBS <<<"$(pkg-config --libs $PKGS)"
NK_LIBS=(build-fuzz/subprojects/libnkutils/bindings/libnkutils-bindings-1.a
         build-fuzz/subprojects/libnkutils/core/libnkutils-1.a)

THEME_OBJS=("$O/config_config.c.o" "$O/source_helper.c.o" "$O/source_xrmoptions.c.o"
            "$O/source_theme.c.o" "$O/source_css-colors.c.o" "$O/source_rofi-types.c.o"
            "$O/meson-generated_theme-lexer.c.o" "$O/meson-generated_theme-parser.c.o"
            "$O/meson-generated_.._resources.c.o")
declare -A OBJS=(
  [fuzz_theme_parser]="${THEME_OBJS[*]}"
  [fuzz_helper_tokenize]="${THEME_OBJS[*]}"
  [fuzz_history]="$O/source_history.c.o $O/config_config.c.o"
  [fuzz_helper_strings]="${THEME_OBJS[*]}"
  [fuzz_drun_desktop]="${THEME_OBJS[*]} $O/source_mode.c.o $O/source_history.c.o $O/source_modes_drun.c.o $O/source_timings.c.o"
  [fuzz_drun_cache]="${THEME_OBJS[*]} $O/source_mode.c.o $O/source_history.c.o $O/source_modes_drun.c.o $O/source_timings.c.o"
  [fuzz_dmenu]="${THEME_OBJS[*]} $O/source_mode.c.o $O/source_history.c.o $O/source_modes_dmenu.c.o $O/source_modes_script.c.o $O/source_timings.c.o build-fuzz/mayhem/view_stubs.o"
  [fuzz_ssh_mode]="${THEME_OBJS[*]} $O/source_mode.c.o $O/source_history.c.o $O/source_modes_ssh.c.o"
)

mkdir -p build-fuzz/mayhem
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.c -o build-fuzz/mayhem/lsan_off.o
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o build-fuzz/mayhem/standalone_main.o
$CC $FUZZ_CFLAGS "${INC[@]}" "${PKG_CFLAGS[@]}" -c mayhem/harnesses/stubs.c -o build-fuzz/mayhem/stubs.o
$CC $FUZZ_CFLAGS "${INC[@]}" "${PKG_CFLAGS[@]}" -c mayhem/harnesses/view_stubs.c -o build-fuzz/mayhem/view_stubs.o
for h in "${!OBJS[@]}"; do
  read -r -a objs <<<"${OBJS[$h]}"
  $CC $FUZZ_CFLAGS "${INC[@]}" "${PKG_CFLAGS[@]}" -c "mayhem/harnesses/$h.c" -o "build-fuzz/mayhem/$h.o"
  common=("build-fuzz/mayhem/$h.o" build-fuzz/mayhem/stubs.o build-fuzz/mayhem/lsan_off.o "${objs[@]}"
          "${NK_LIBS[@]}" "${PKG_LIBS[@]}" -lm)
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "${common[@]}" -o "/mayhem/$h"
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS build-fuzz/mayhem/standalone_main.o "${common[@]}" -o "/mayhem/$h-standalone"
done

# 2) Upstream's own test suite (libcheck + plain test executables), NORMAL flags, separate tree.
#    mayhem/test.sh only runs it (meson test --no-rebuild).
if [ ! -f build-tests/build.ninja ]; then
  env -u CFLAGS -u LDFLAGS meson setup build-tests "${MESON_OPTS[@]}" -Dcheck=enabled \
    -Dc_args="$COVERAGE_FLAGS" -Dc_link_args="$COVERAGE_FLAGS"
fi
ninja -C build-tests -j"$MAYHEM_JOBS"
