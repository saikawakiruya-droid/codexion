# test/ — Codexion test harness

Standalone tests for this project, kept independent from the graded submission
(per `cc_space/CLAUDE.md`: tests live in their own folder and are not norm-checked
or part of the 42 evaluation).

## What's here

- **`test_parse_args.c`** — a table-driven test program for `parse_args()`
  (`src/parse_args.c`). It does **not** link `main.c`; it links directly against
  `src/parse_args.c` and `src/arg_error.c`.

Each test case is one row: an `argv[9]` (program name + the 8 positional
arguments), whether `parse_args()` is expected to return `true`/`false`, and —
for the `true` cases — the `t_config` values it should have produced. The
runner calls `parse_args()`, compares the return value, and (on success)
compares every field of the resulting `t_config` against the expected values.

### Coverage (22 cases)

- **Valid**: normal mid-range values with `fifo` and `edf`; the degenerate
  `number_of_coders = 1` case with the `time_to_*` fields at `0`; a leading
  `+` sign; leading zeros (`"007"`); a value at exactly `INT_MAX`.
- **Invalid — numeric**: `0` where a field requires `>= 1`
  (`number_of_coders`, `time_to_burnout`, `number_of_compiles_required`);
  a negative number; non-numeric text; a decimal point; trailing garbage
  after digits (`"5abc"`); leading/trailing whitespace; an empty string;
  `INT_MAX + 1` (overflow); hex notation (`"0x10"`); a lone `"+"`.
- **Invalid — scheduler**: wrong case (`"FIFO"`), an unrelated value, and an
  empty string.

See `docs/decisions.md` (2026-09-10 / 2026-09-11) for why these particular
boundaries were chosen (e.g. why `time_to_compile`/`debug`/`refactor` allow
`0` but `number_of_coders` doesn't).

## Running

From the project root:

```sh
make test
```

This builds `test/test_parse_args` and runs it. Exit code is `0` when every
case (and every field of a passing case) matched expectations, `1` otherwise.
Output is one `[PASS]`/`[FAIL]` line per case, plus a summary line and, on a
field mismatch, an extra `[FAIL]` line naming the field.

To also see *why* `parse_args()` rejected an argument, build the DEBUG
diagnostic in manually (the test binary itself doesn't need it — a failing
case already prints expected vs. actual):

```sh
cc -Wall -Wextra -I. -DDEBUG test/test_parse_args.c src/parse_args.c src/arg_error.c -o test/test_parse_args
./test/test_parse_args
```

## Adding a case

Append an entry to the `cases[]` array in `test_parse_args.c`: a label, the 9
`argv` strings, `expect_ok`, and (only checked when `expect_ok` is `true`) the
expected `t_config`. No other file needs to change.

## Why a separate folder

Per `cc_space/CLAUDE.md`'s test policy: tests are structured to be separable
from the project, and both the project and the test folder carry their own
`README.md`. This also means `test/*.c` is free to use any libc function or
style choice without affecting the graded (norm-checked) part of the project.
