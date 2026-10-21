# Codexion test suite

Tests for `codexion`, independent from the project build: the project
`Makefile` does not know about this folder, and this folder only uses the
project binary (`../codexion`, built with `make -C ..`) and the sources
(for the sanitizer builds, compiled into `test/build/`).

Requirements: bash, awk, `timeout` (coreutils), cc with
`-fsanitize=address,undefined` and `-fsanitize=thread` support.

## Usage

```sh
make -C test                 # args + behaviour + liveness (RUNS=5)
make -C test RUNS=20         # same, every liveness scenario 20 times
make -C test liveness RUNS=20
make -C test sanitize        # ASan/LSan/UBSan and TSan builds
make -C test clean
```

Every script exits with a non-zero status on failure, so `make` stops.
Set `VERBOSE=1` to print the reason of each liveness failure, and
`KEEP_FAILED_LOGS=<dir>` to keep the logs of failed runs.

## Files

| File | What it checks |
| --- | --- |
| `check_log.awk` | Validator for one log: line format, coder ids, timestamps never decreasing, per-coder state machine (take, take, compile, debug, refactor), exactly two dongles before compiling, no neighbour compiling with a shared dongle, dongle cooldown respected, compile duration, no compile after the burnout deadline, nothing after `burned out`, burnout reported between the deadline and deadline + 10 ms, and the stop condition (`done`: no burnout and every coder compiled enough; `burnout`: exactly one `burned out` line). |
| `run_case.sh` | Runs the binary once with a timeout and validates its log with `check_log.awk`. |
| `liveness.sh` | Repeats a matrix of scenarios: feasible `edf` cases (odd and even numbers of coders, short debug/refactor times, cooldown, 200 coders) and two `fifo` cases must finish without burnout; infeasible cases and the single coder must burn out correctly. Prints failures per scenario. |
| `test_args.sh` | Invalid input (wrong count, negative, non-integer, overflow, 0 coders, bad scheduler) is rejected with one stderr line, no stdout and a non-zero status; valid edge values (zeros, large values, leading zeros) are accepted. |
| `test_behaviour.sh` | Single coder (one dongle taken, burnout at 800 ms), unbuffered output through a pipe, deterministic start order (odd-numbered coders first), scheduler order with 2 and 3 coders (`check_order.awk`), burnout as the single last line, completion with enough compiles. |
| `check_order.awk` | With at most 3 coders every pair shares a dongle, so when a coder starts compiling no other coder that was already waiting may come before it in the scheduler order (`fifo`: earlier arrival, `edf`: earlier deadline). |
| `sanitize.sh` | Runs the ASan/LSan/UBSan build (completion, burnout, single coder, 200 coders, invalid arguments) and the TSan build (including 200 coders) and fails on any sanitizer report. |

## Notes

* Timestamps are truncated to milliseconds, so the checkers allow 1 ms of
  rounding (2 ms in `check_order.awk`).
* Liveness results depend on the machine load: run the liveness matrix on
  an otherwise idle machine.
* Under ThreadSanitizer the program is much slower, so only sanitizer
  reports are checked there, not timings.
