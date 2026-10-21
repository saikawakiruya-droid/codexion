#!/bin/bash
# Behaviour checks that need more than the generic log checker.
# usage: test_behaviour.sh <binary>

BIN="$1"
DIR="$(dirname "$0")"
FAILS=0
OUT=$(mktemp)

fail() {
	echo "FAIL: $*"
	FAILS=$((FAILS + 1))
}

# --- single coder: one dongle only, takes it, burns out at time_to_burnout
timeout 5 "$BIN" 1 800 200 200 200 5 0 edf > "$OUT"
if [ "$(sed -n 1p "$OUT")" != "0 1 has taken a dongle" ] \
	|| [ "$(wc -l < "$OUT")" -ne 2 ] \
	|| ! sed -n 2p "$OUT" | grep -Eq '^(80[0-9]|810) 1 burned out$'; then
	fail "single coder output: $(tr '\n' '|' < "$OUT")"
fi

# --- output is unbuffered: the first line reaches a pipe immediately,
#     long before the program ends (burnout at 3000 ms)
FIRST=$(timeout 5 "$BIN" 1 3000 200 200 200 5 0 edf | {
	read -r -t 1 LINE && echo "$LINE"; cat > /dev/null; })
if [ "$FIRST" != "0 1 has taken a dongle" ]; then
	fail "first line not delivered through a pipe within 1 s (got '$FIRST')"
fi

# --- deterministic start: all requests arrive at 0, ties are broken in
#     favour of odd-numbered coders, then smaller numbers
timeout 10 "$BIN" 3 700 200 100 100 2 0 edf > "$OUT"
ORDER=$(grep "is compiling" "$OUT" | head -3 | awk '{printf "%s ", $2}')
if [ "$ORDER" != "1 3 2 " ]; then
	fail "edf start order with 3 coders is '$ORDER', expected '1 3 2 '"
fi
timeout 10 "$BIN" 4 1000 200 100 100 2 0 fifo > "$OUT"
FIRST2=$(grep "is compiling" "$OUT" | head -2 | awk '{print $2}' | sort | tr '\n' ' ')
if [ "$FIRST2" != "1 3 " ]; then
	fail "fifo start with 4 coders: first compilers '$FIRST2', expected '1 3 '"
fi

# --- arbitration order when every coder shares a dongle with every other
for args in "3 700 200 100 100 10 0 fifo" "3 700 200 100 100 10 0 edf" \
	"3 1000 200 50 120 8 0 fifo" "3 1000 200 50 120 8 0 edf" \
	"2 1000 100 0 300 8 0 fifo" "3 800 100 0 0 10 50 edf"; do
	set -- $args
	timeout 30 "$BIN" "$@" > "$OUT"
	RES=$(awk -v n="$1" -v ttb="$2" -v tr="$5" -v mode="$8" \
		-f "$DIR/check_order.awk" < "$OUT")
	if [ $? -ne 0 ]; then
		fail "order [$args]: $RES"
	fi
done

# --- no line after the end of the simulation, burnout line is the last
timeout 10 "$BIN" 4 310 200 100 100 10 0 edf > "$OUT"
if [ "$(grep -c 'burned out' "$OUT")" -ne 1 ] \
	|| ! tail -1 "$OUT" | grep -q 'burned out$'; then
	fail "burnout must be the single, last line"
fi

# --- all done: stops by itself, every coder compiled enough, no burnout
timeout 20 "$BIN" 5 800 200 100 100 4 0 edf > "$OUT"
RC=$?
if [ $RC -ne 0 ] || grep -q 'burned out' "$OUT"; then
	fail "run to completion (rc=$RC)"
fi
for id in 1 2 3 4 5; do
	C=$(grep -c "^[0-9]* $id is debugging$" "$OUT")
	[ "$C" -ge 4 ] || fail "coder $id compiled $C times, expected >= 4"
done

rm -f "$OUT"
if [ $FAILS -eq 0 ]; then
	echo "behaviour: OK"
fi
[ $FAILS -eq 0 ]
