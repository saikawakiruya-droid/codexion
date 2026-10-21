#!/bin/bash
# Repeat feasible / infeasible scenarios and report failures per case.
# usage: liveness.sh <binary> [runs]

BIN="$1"
RUNS="${2:-5}"
DIR="$(dirname "$0")"
TOTAL_FAIL=0

# expect | arguments
CASES=(
"done|3 700 200 100 100 15 0 edf"
"done|5 800 200 100 100 20 0 edf"
"done|7 800 200 100 100 15 0 edf"
"done|4 410 200 100 100 20 0 edf"
"done|5 800 200 200 200 7 0 edf"
"done|5 1000 200 100 100 20 0 edf"
"done|3 700 200 90 100 15 0 edf"
"done|3 700 200 100 100 15 10 edf"
"done|200 800 200 200 200 3 0 edf"
"done|4 1000 100 100 100 5 300 edf"
"done|2 410 200 0 0 10 0 edf"
"done|5 800 200 200 200 7 0 fifo"
"done|4 410 200 100 100 20 0 fifo"
"burnout|3 590 200 100 100 15 0 edf"
"burnout|4 310 200 100 100 10 0 edf"
"burnout|2 410 200 200 200 5 0 fifo"
"burnout|1 800 200 200 200 5 0 fifo"
"burnout|1 800 200 200 200 5 0 edf"
)

printf "%-34s %-8s %s\n" "arguments" "expect" "failures/runs"
for c in "${CASES[@]}"; do
	EXPECT="${c%%|*}"
	ARGS="${c#*|}"
	FAILS=0
	for ((r = 0; r < RUNS; r++)); do
		RES=$("$DIR/run_case.sh" "$BIN" "$EXPECT" $ARGS)
		if [ $? -ne 0 ]; then
			FAILS=$((FAILS + 1))
			[ -n "$VERBOSE" ] && echo "    $RES"
		fi
	done
	printf "%-34s %-8s %d/%d\n" "$ARGS" "$EXPECT" "$FAILS" "$RUNS"
	TOTAL_FAIL=$((TOTAL_FAIL + FAILS))
done
[ $TOTAL_FAIL -eq 0 ]
