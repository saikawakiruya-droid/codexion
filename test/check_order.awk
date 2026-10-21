# Check arbitration order on a log of a run with n <= 3 coders, where
# every pair of coders shares a dongle (so the scheduler order applies to
# all waiting coders).
#
# Variables: n, ttb (time_to_burnout), tr (time_to_refactor),
#            mode ("fifo" or "edf")
#
# A coder is "waiting" from the end of its refactoring (or from 0) until
# it compiles. When coder X starts compiling, no other coder Y that was
# already waiting must be ahead of X in the scheduler order:
#   fifo: Y arrived earlier than X
#   edf : Y's deadline (last compile start + ttb) is earlier than X's
# A margin absorbs millisecond truncation of the timestamps.

BEGIN {
	margin = 2
	for (i = 1; i <= n; i++) {
		arrival[i] = 0
		last[i] = 0
		waiting[i] = 1
	}
	compiles = 0
}

function key(i) {
	if (mode == "fifo")
		return arrival[i]
	return last[i] + ttb
}

/ is refactoring$/ {
	arrival[$2] = $1 + tr
	waiting[$2] = 1
}

/ is compiling$/ {
	x = $2 + 0
	t = $1 + 0
	for (y = 1; y <= n; y++) {
		if (y == x || !waiting[y] || arrival[y] > t - margin)
			continue
		if (key(y) < key(x) - margin) {
			print "FAIL line " NR ": coder " x " served before coder " y \
				" (keys " key(x) " vs " key(y) ")"
			bad = 1
			exit 1
		}
	}
	waiting[x] = 0
	last[x] = t
	compiles++
	order = order " " x
}

END {
	if (bad)
		exit 1
	print "OK compiles=" compiles " first:" substr(order, 1, 12)
}
