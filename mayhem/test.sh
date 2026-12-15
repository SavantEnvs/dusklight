#!/usr/bin/env bash
#
# mayhem/test.sh — run the known-answer suites build.sh produced (upstream ships no tests):
#  - mayhem/tests/wav_selftest.cpp: the mod WAV loader; asserts decoded values (sample rate,
#    sample count, big-endian sample words, checksum of mods/audio_mod/res/go.wav) or the exact
#    error code for a malformed file;
#  - mayhem/tests/mod_bundle_selftest.cpp: mod package validation; asserts the metadata read from
#    committed .dusk packages, icon/banner resolution, native-library detection and rejections;
#  - mayhem/tests/save_selftest.cpp: save import; asserts the GCI header fields, the .dusksave
#    metadata and mod sidecar contents read from committed files, and exact rejection messages.
# A no-op binary prints nothing and fails every case.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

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

# run_suite <binary> <expected case count> <args...>: adds to PASSED/FAILED; a missing binary, a
# crash or a case that printed nothing counts as failed.
PASSED=0
FAILED=0
run_suite() {
  local bin="$1" expected="$2"; shift 2
  if [ ! -x "$bin" ]; then
    echo "missing $bin — run mayhem/build.sh first" >&2
    FAILED=$(( FAILED + expected ))
    return
  fi
  local out rc passed failed missing
  out="$("$bin" "$@" 2>&1)"
  rc=$?
  echo "$out"
  passed=$(grep -c '^PASS ' <<<"$out" || true)
  failed=$(grep -c '^FAIL ' <<<"$out" || true)
  missing=$(( expected - passed - failed ))
  [ "$missing" -gt 0 ] || missing=0
  failed=$(( failed + missing ))
  if [ "$rc" -ne 0 ] && [ "$failed" -eq 0 ]; then failed=1; fi
  PASSED=$(( PASSED + passed ))
  FAILED=$(( FAILED + failed ))
}

run_suite "$SRC/mayhem/build/test/wav_selftest" 10 "$SRC/mods/audio_mod/res/go.wav"
run_suite "$SRC/mayhem/build/test/mod_bundle_selftest" 4 "$SRC/mayhem/fuzz_mod_bundle/testsuite"
run_suite "$SRC/mayhem/build/test/save_selftest" 5 "$SRC/mayhem/fuzz_read_artifact/testsuite"
emit_ctrf "dusk-selftest" "$PASSED" "$FAILED"
