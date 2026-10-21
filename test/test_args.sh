#!/bin/bash
# Argument validation: invalid input must print exactly one line on stderr,
# nothing on stdout, and exit with a non-zero status. Valid edge values
# must be accepted.
# usage: test_args.sh <binary>

BIN="$1"
FAILS=0
OUT=$(mktemp)
ERR=$(mktemp)

expect_reject() {
	timeout 5 "$BIN" "$@" > "$OUT" 2> "$ERR"
	RC=$?
	if [ $RC -eq 0 ] || [ $RC -eq 124 ] || [ -s "$OUT" ] \
		|| [ "$(wc -l < "$ERR")" -ne 1 ]; then
		echo "FAIL reject: [$*] rc=$RC stdout=$(wc -c < "$OUT")B stderr=$(wc -l < "$ERR") lines"
		FAILS=$((FAILS + 1))
	fi
}

expect_accept() {
	timeout 5 "$BIN" "$@" > "$OUT" 2> "$ERR"
	RC=$?
	if [ $RC -ne 0 ] || [ -s "$ERR" ]; then
		echo "FAIL accept: [$*] rc=$RC stderr=$(head -c 200 "$ERR")"
		FAILS=$((FAILS + 1))
	fi
}

# wrong number of arguments
expect_reject
expect_reject 4 800 200 200 200 5 0
expect_reject 4 800 200 200 200 5 0 edf extra
# negative numbers, non-integers, junk
expect_reject -4 800 200 200 200 5 0 edf
expect_reject 4 -800 200 200 200 5 0 edf
expect_reject 4 800 -200 200 200 5 0 edf
expect_reject 4 800 200 -1 200 5 0 edf
expect_reject 4 800 200 200 -1 5 0 edf
expect_reject 4 800 200 200 200 -5 0 edf
expect_reject 4 800 200 200 200 5 -1 edf
expect_reject 4.5 800 200 200 200 5 0 edf
expect_reject 4 800.0 200 200 200 5 0 edf
expect_reject 4 abc 200 200 200 5 0 edf
expect_reject 4 800 200 200 200 5 0x10 edf
expect_reject "" 800 200 200 200 5 0 edf
expect_reject " 4" 800 200 200 200 5 0 edf
expect_reject "4 " 800 200 200 200 5 0 edf
expect_reject +4 800 200 200 200 5 0 edf
# out of int range
expect_reject 4 2147483648 200 200 200 5 0 edf
expect_reject 4 800 200 200 200 99999999999999999999 0 edf
# number_of_coders must be at least 1
expect_reject 0 800 200 200 200 5 0 edf
# scheduler must be exactly fifo or edf
expect_reject 4 800 200 200 200 5 0 FIFO
expect_reject 4 800 200 200 200 5 0 EDF
expect_reject 4 800 200 200 200 5 0 rr
expect_reject 4 800 200 200 200 5 0 "edf "
expect_reject 4 800 200 200 200 5 0 ""
expect_reject 4 800 200 200 200 5 0 fifoo

# accepted edge values
expect_accept 1 800 200 200 200 5 0 edf
expect_accept 4 800 200 200 200 0 0 fifo
expect_accept 4 0 200 200 200 5 0 edf
expect_accept 4 800 0 0 0 3 0 edf
expect_accept 4 800 200 200 200 2 0 edf
expect_accept 3 2147483647 0 0 0 1 0 fifo
expect_accept 004 0800 200 200 200 2 000 edf

# required == 0: nothing to do, no output at all
timeout 5 "$BIN" 4 800 200 200 200 0 0 edf > "$OUT" 2>&1
if [ -s "$OUT" ]; then
	echo "FAIL: output with number_of_compiles_required = 0"
	FAILS=$((FAILS + 1))
fi

rm -f "$OUT" "$ERR"
if [ $FAILS -eq 0 ]; then
	echo "args: OK"
fi
[ $FAILS -eq 0 ]
