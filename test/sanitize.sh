#!/bin/bash
# Run sanitizer builds on representative scenarios.
# usage: sanitize.sh <asan binary> <tsan binary>
# A run fails if the sanitizer reports anything (errors, leaks, races).

ASAN_BIN="$1"
TSAN_BIN="$2"
FAILS=0
LOG=$(mktemp)

run_san() {
	local kind="$1" bin="$2"
	shift 2
	timeout 120 "$bin" "$@" > /dev/null 2> "$LOG"
	local rc=$?
	if grep -Eq 'AddressSanitizer|LeakSanitizer|ThreadSanitizer|runtime error' "$LOG" \
		|| [ $rc -eq 124 ] || [ $rc -ge 128 ]; then
		echo "FAIL $kind [$*] rc=$rc"
		grep -E 'SUMMARY|WARNING|ERROR' "$LOG" | head -5
		FAILS=$((FAILS + 1))
	else
		echo "ok   $kind [$*]"
	fi
}

export ASAN_OPTIONS="detect_leaks=1"
export TSAN_OPTIONS="halt_on_error=0"

for args in "5 800 200 100 100 5 0 edf" "4 310 200 100 100 10 0 edf" \
	"1 800 200 200 200 5 0 fifo" "4 1000 100 100 100 3 300 fifo" \
	"200 800 200 200 200 2 0 edf" "4 800 200 200 200 0 0 edf" \
	"0 800 200 200 200 5 0 edf" "4 800 200 200 200 5 0 rr" "4 800"; do
	run_san asan "$ASAN_BIN" $args
done

for args in "5 800 200 100 100 5 0 edf" "4 310 200 100 100 10 0 edf" \
	"1 800 200 200 200 5 0 fifo" "3 700 200 100 100 5 10 fifo" \
	"7 800 200 100 100 4 0 edf" "200 800 200 200 200 2 0 edf" \
	"200 800 200 200 200 2 0 fifo" "4 0 0 0 0 5 0 edf"; do
	run_san tsan "$TSAN_BIN" $args
done

rm -f "$LOG"
[ $FAILS -eq 0 ] && echo "sanitizers: OK"
[ $FAILS -eq 0 ]
