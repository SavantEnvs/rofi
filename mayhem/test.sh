#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# Upstream's own unit tests (test/*.c), built by mayhem/build.sh into build-tests/ with normal flags.
# A test passes only if it exits 0 AND printed its assertion results: the plain tests print one
# "Test N passed (...)" line per assertion, the libcheck suites a "100%: Checks: N, Failures: 0,
# Errors: 0" summary. An executable that exits 0 without those lines (a no-op) counts as FAILED.
TESTS=(box helper helper_config_cmdline_parser helper_expand helper_pidfile helper_tokenize
       history mode scrollbar textbox theme_parser widget)
passed=0 failed=0
for t in "${TESTS[@]}"; do
  bin="$SRC/build-tests/$t.test"
  if [ ! -x "$bin" ]; then
    echo "FAIL $t: $bin missing (mayhem/build.sh should have built it)" >&2
    failed=$((failed + 1)); continue
  fi
  out="$("$bin" 2>&1)"; rc=$?
  asserts=$(printf '%s\n' "$out" | grep -cE '^Test +[0-9]+ passed')
  bad=$(printf '%s\n' "$out" | grep -cE '^Test +[0-9]+ failed|Failures: [1-9]|Errors: [1-9]')
  checks=$(printf '%s\n' "$out" | sed -nE 's/^100%: Checks: ([0-9]+), Failures: 0, Errors: 0$/\1/p' | head -1)
  if [ "$rc" -eq 0 ] && [ "$bad" -eq 0 ] && { [ "$asserts" -gt 0 ] || [ "${checks:-0}" -gt 0 ]; }; then
    echo "PASS $t (${asserts} assertions, ${checks:-0} checks)"
    passed=$((passed + 1))
  else
    echo "FAIL $t (exit $rc, ${asserts} assertions, ${checks:-0} checks)" >&2
    printf '%s\n' "$out" | tail -20 >&2
    failed=$((failed + 1))
  fi
done
emit_ctrf "rofi-unit-tests" "$passed" "$failed" 0
