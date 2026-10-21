#!/bin/bash
# Run codexion once and validate its log.
# usage: run_case.sh <binary> <expect: done|burnout|any> <8 program args...>
# Prints the checker verdict; exit status 0 = OK.

BIN="$1"
EXPECT="$2"
shift 2
N="$1"; TTB="$2"; TC="$3"; REQ="$6"; CD="$7"

OUT=$(mktemp)
timeout 60 "$BIN" "$@" > "$OUT"
RC=$?
if [ $RC -ne 0 ]; then
	echo "FAIL: exit status $RC for: $*"
	rm -f "$OUT"
	exit 1
fi
awk -v n="$N" -v ttb="$TTB" -v tc="$TC" -v cd="$CD" -v req="$REQ" \
	-v expect="$EXPECT" -f "$(dirname "$0")/check_log.awk" < "$OUT"
RC=$?
if [ $RC -ne 0 ] && [ -n "$KEEP_FAILED_LOGS" ]; then
	cp "$OUT" "$KEEP_FAILED_LOGS/fail_$(echo "$*" | tr ' ' '_')_$$.log"
fi
rm -f "$OUT"
exit $RC
