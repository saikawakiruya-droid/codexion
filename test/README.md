# Codexion test suite

Tests for `codexion`, written as C programs and independent from the
project build: the project `Makefile` does not know about this folder, and
this folder only uses the project binary (`../codexion`, built with
`make -C ..`) and the sources (for the sanitizer builds). Everything is
built into `test/build/`. The test programs are not part of the graded
project, so they are not subject to the 42 Norm or to the function
whitelist (they use `fork`, `execv`, `tmpfile`, `poll`, ...).

Requirements: cc and make on Linux; cc with `-fsanitize=address,undefined`
and `-fsanitize=thread` support for `make sanitize`.

## Usage

```sh
make -C test                 # args + behaviour + edge + liveness (RUNS=3, ~6 min)
make -C test RUNS=20         # same, every liveness scenario 20 times
make -C test liveness RUNS=20
make -C test sanitize        # ASan/LSan/UBSan and TSan builds
make -C test clean

# one liveness scenario only, e.g. 10 times:
test/build/test_liveness ./codexion 10 done "5 800 200 100 100 20 0 edf"
```

Every test program exits with a non-zero status on failure, so `make`
stops. The program output is captured in temporary files (`tmpfile()`,
i.e. `/tmp`), never read through a pipe while it runs, so the checker does
not slow the simulation down.

## Files

| File | What it contains / checks |
| --- | --- |
| `harness.h`, `harness.c` | Shared helpers: run the binary with a timeout and capture stdout, stderr and the exit status; split an argument string. |
| `check_log.c` | `check_log()`: validator for one log: line format, coder ids, timestamps never decreasing, per-coder state machine (take, take, compile, debug, refactor), exactly two dongles before compiling, no neighbour compiling with a shared dongle, dongle cooldown respected, compile duration, no compile after the burnout deadline, nothing after `burned out`, burnout reported between the deadline and deadline + 10 ms, and the stop condition (`done`: no burnout and every coder compiled enough; `burnout`: exactly one `burned out` line). `check_order()`: with at most 3 coders every pair shares a dongle, so when a coder starts compiling no other coder that was already waiting may come before it in the scheduler order (`fifo`: earlier arrival, `edf`: earlier deadline). |
| `test_args.c` | Wrong argument count: the usage line on stderr, exit 1. Invalid value (negative, non-integer, junk, spaces, lone `+`, `+-5`, `++5`, overflow, 0 coders, bad scheduler) at every position: exactly `Error: invalid argument <position>: <value>` on stderr (first invalid value and its 1-based position; empty shown as `""`), no stdout, exit 1. Valid edge values (zeros, `INT_MAX`, leading zeros, leading `+`) are accepted; `number_of_compiles_required = 0` prints nothing. |
| `test_behaviour.c` | Single coder (one dongle taken at 0, burnout at 800 ms, two lines), unbuffered output through a pipe, deterministic start (initial requests enqueued odd-numbered coders first before the gate opens, so edf ties at 0 go 1, 3, 2 with 3 coders; fifo with 4 coders starts 1 and 3), scheduler order with 2 and 3 coders (`check_order()`), burnout as the single last line, completion with enough compiles. Every log is also validated by `check_log()`. |
| `test_edge.c` | Failure and edge cases. The log cannot be written (standard output closed, `/dev/full`) with several argument lists: the program must stop by itself with exit status 1 and exactly `Error: write failed` on stderr. A pipe nobody reads: the process is killed by `SIGPIPE` (status 141; recorded as a known limit). Not enough memory for 3000 threads (`RLIMIT_AS`): exit status 1 and one of the two error lines. Edge values that run: `time_to_burnout` 0 (one final `burned out`), durations 0, `INT_MAX` burnout. |
| `test_liveness.c` | Repeats a matrix of scenarios: feasible `edf` cases (odd and even numbers of coders, short debug/refactor times, cooldown, 200 coders) and two `fifo` cases must finish without burnout; infeasible cases and the single coder must end with exactly one, final, on-time `burned out`. Prints failures per scenario and the first failure reason. |
| `test_sanitize.c` | Runs the ASan/LSan/UBSan build (completion, burnout, single coder, cooldown, 200 coders, required = 0, invalid arguments) and the TSan build (including 200 coders) and fails on any sanitizer report, crash or timeout. |

## Notes

* Timestamps are truncated to milliseconds, so the checkers allow 1 ms of
  rounding (2 ms in `check_order()`).
* Liveness results depend on the machine load: run the liveness matrix on
  an otherwise idle machine, and with the test folder on a local file
  system.
* Under ThreadSanitizer the program is much slower, so only sanitizer
  reports are checked there, not timings.
