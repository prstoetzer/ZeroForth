#!/bin/sh
# SPDX-License-Identifier: MIT
# Runs the ZeroForth test suites.
#   tests/run-tests.sh [path/to/zeroforth]
# Set ZF_RUNNER to run the binary under an emulator, for example
#   ZF_RUNNER="qemu-aarch64 -L /usr/aarch64-linux-gnu" tests/run-tests.sh build-arm64/zeroforth
set -u
here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "$here/.." && pwd)
zf=${1:-zeroforth}
case "$zf" in /*) ;; */*) zf="$(pwd)/$zf" ;; esac
runner=${ZF_RUNNER:-}

scratch=$(mktemp -d "${TMPDIR:-/tmp}/zeroforth-tests.XXXXXX")
cp -r "$here/forth2012" "$here/zeroforth-tests.fs" "$scratch/"
export HOME="$scratch"                 # keep the tests away from your ~/forth
export ZEROFORTH_DATA="$src"           # the library and examples in this tree
unset ZEROFORTH_PATH

failed=0
pass() { printf '  %-34s ok\n' "$1"; }
fail() {   # fail NAME [LOG]: report, and show the end of the log
    printf '  %-34s FAILED\n' "$1"
    failed=1
    [ $# -gt 1 ] && [ -f "$2" ] && tail -n 8 "$2" | sed 's/^/      /'
}

run() {   # run DIR LOGFILE ARGS...  (input from /dev/null, 300 s limit)
    dir=$1 log=$2
    shift 2
    (cd "$dir" && timeout 300 $runner "$zf" --tty --no-startup "$@" </dev/null >"$log" 2>&1)
}

echo "ZeroForth tests ($zf)"

# Forth 2012 word sets: the error report must total 0.
log="$scratch/forth2012.log"
run "$scratch/forth2012" "$log" runtests.fth -e bye
if grep -Eq '^Total +0 *$' "$log"; then pass "Forth 2012 test suite"; else fail "Forth 2012 test suite" "$log"; fi

# Floating point: every #ERRORS line 0, and Paranoia happy.
log="$scratch/fp.log"
run "$scratch/forth2012/fp" "$log" runfptests.fth -e bye
if grep -q '#ERRORS:' "$log" && ! grep '#ERRORS:' "$log" | grep -qv '#ERRORS: 0' &&
   grep -q 'No failures, defects nor flaws' "$log"; then
    pass "floating-point tests"
else
    fail "floating-point tests" "$log"
fi

# ZeroForth's own words.
log="$scratch/zeroforth.log"
run "$scratch" "$log" zeroforth-tests.fs
status=$?
if [ $status -eq 0 ] && grep -q 'ZeroForth tests: 0 errors' "$log"; then
    pass "ZeroForth extensions"
else
    fail "ZeroForth extensions" "$log"
fi

# Every example and library file must load cleanly (no screen needed: at the
# end of the input, waiting for a key gives Esc, so the demos stop at once).
if (cd "$scratch" && $runner "$zf" --tty --no-startup -e "[DEFINED] CLS . BYE" </dev/null 2>/dev/null) | grep -q -- '-1'; then
    mkdir -p "$scratch/forth"
    cp -r "$src/examples" "$scratch/forth/"
    for f in "$src"/examples/*.fs "$src"/lib/*.fs; do
        name=$(basename "$f")
        log="$scratch/load-$name.log"
        run "$scratch/forth" "$log" "$f" -e "CR .( DEPTH=) DEPTH . BYE"
        if grep -q 'DEPTH=0 *$' "$log" && ! grep -q '\^\^*$' "$log"; then
            pass "loads $name"
        else
            fail "loads $name" "$log"
        fi
    done
else
    echo "  (examples skipped: this build has no graphics words)"
fi

if [ $failed -ne 0 ]; then
    echo "Some tests FAILED; the logs are in $scratch"
    exit 1
fi
rm -rf "$scratch"
echo "All tests passed."
