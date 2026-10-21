# Validate a codexion log read on stdin.
#
# Variables (pass with -v):
#   n       number_of_coders
#   ttb     time_to_burnout
#   tc      time_to_compile
#   cd      dongle_cooldown
#   req     number_of_compiles_required
#   expect  "done"    : must finish with every coder having compiled req times
#           "burnout" : must end with exactly one "burned out" line
#           "any"     : either outcome, but the outcome must be consistent
#
# Prints "OK <summary>" or "FAIL <reason>" and exits 0 / 1.

function fail(msg) {
	print "FAIL line " NR ": " msg " [" $0 "]"
	failed = 1
	exit 1
}

# 1-based ids of the coders sharing a dongle with coder x
function left_nb(x) { return (x == 1) ? n : x - 1 }
function right_nb(x) { return (x == n) ? 1 : x + 1 }

BEGIN {
	tol = 1          # ms: timestamps are truncated to the millisecond
	last_ts = -1
	burn_lines = 0
	for (i = 1; i <= n; i++) {
		state[i] = "start"   # last logged state
		takes[i] = 0         # "has taken" since last compile
		cstart[i] = 0        # last compile start (0 = simulation start)
		cend[i] = -1000000   # last compile end ("is debugging" timestamp)
		count[i] = 0
	}
}

{
	if (burn_lines > 0)
		fail("line printed after burned out")
	if ($0 !~ /^[0-9]+ [0-9]+ (has taken a dongle|is compiling|is debugging|is refactoring|burned out)$/)
		fail("bad format")
	ts = $1 + 0
	id = $2 + 0
	msg = $0
	sub(/^[0-9]+ [0-9]+ /, "", msg)
	if (id < 1 || id > n)
		fail("coder id out of range")
	if (ts < last_ts)
		fail("timestamp goes backwards")
	last_ts = ts

	if (msg == "has taken a dongle") {
		if (state[id] != "start" && state[id] != "refactoring" && state[id] != "taken")
			fail("take while " state[id])
		takes[id]++
		max_takes = (n == 1) ? 1 : 2
		if (takes[id] > max_takes)
			fail("more dongles than available")
		state[id] = "taken"
	} else if (msg == "is compiling") {
		if (state[id] != "taken" || takes[id] != 2)
			fail("compiling without exactly two dongles")
		if (ts - cstart[id] > ttb)
			fail("compiled after its burnout deadline (" ts - cstart[id] " ms)")
		# a neighbour sharing a dongle must not be compiling
		if (state[left_nb(id)] == "compiling" || state[right_nb(id)] == "compiling")
			fail("neighbour is compiling with a shared dongle")
		# dongle cooldown since the neighbour released it
		if (ts + tol < cend[left_nb(id)] + cd || ts + tol < cend[right_nb(id)] + cd)
			fail("dongle taken before its cooldown elapsed")
		cstart[id] = ts
		takes[id] = 0
		state[id] = "compiling"
	} else if (msg == "is debugging") {
		if (state[id] != "compiling")
			fail("debugging without compiling")
		if (ts - cstart[id] + tol < tc)
			fail("compile shorter than time_to_compile")
		cend[id] = ts
		count[id]++
		state[id] = "debugging"
	} else if (msg == "is refactoring") {
		if (state[id] != "debugging")
			fail("refactoring without debugging")
		state[id] = "refactoring"
	} else if (msg == "burned out") {
		burn_lines++
		late = ts - cstart[id]
		if (state[id] == "compiling")
			fail("burned out while compiling")
		if (late + tol < ttb)
			fail("burned out too early (" late " ms after compile start)")
		if (late > ttb + 10)
			fail("burnout reported too late (" late - ttb " ms after deadline)")
	}
}

END {
	if (failed)
		exit 1
	done = 1
	minc = -1
	for (i = 1; i <= n; i++) {
		if (count[i] < req)
			done = 0
		if (minc < 0 || count[i] < minc)
			minc = count[i]
	}
	if (burn_lines == 0 && !done) {
		print "FAIL: stopped without burnout before every coder compiled " req " times (min " minc ")"
		exit 1
	}
	if (expect == "done" && burn_lines > 0) {
		print "FAIL: burnout (min compiles " minc ")"
		exit 1
	}
	if (expect == "burnout" && burn_lines != 1) {
		print "FAIL: expected exactly one burnout line"
		exit 1
	}
	if (burn_lines > 0)
		print "OK burnout lines=" NR " min_compiles=" minc
	else
		print "OK done lines=" NR " min_compiles=" minc
	exit 0
}
