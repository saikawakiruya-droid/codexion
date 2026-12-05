*This project has been created as part of the 42 curriculum by &lt;login&gt;.*

# Codexion

## Description

Codexion is a concurrency simulation written in C with POSIX threads.
`number_of_coders` coders sit around a circular table with as many USB
dongles as coders, one dongle between two neighbours. To **compile**, a coder
needs both dongles next to them at the same time; after compiling, they put
the dongles back and **debug**, then **refactor**, then try to compile again.
A coder who has not *started* a compile within `time_to_burnout` ms of the
start of their previous compile (or of the simulation) **burns out**, which
ends the simulation. It also ends when every coder has compiled at least
`number_of_compiles_required` times.

The goal is to share the scarce dongles safely (no duplicated dongle, no
deadlock), fairly (each dongle arbitrates its waiting coders with a `fifo`
or `edf` policy implemented on a hand-written binary heap), and well enough
that no coder starves when the parameters make it possible, while a monitor
thread reports a burnout within 10 ms.

## Instructions

### Build

```sh
make            # builds ./codexion (cc -Wall -Wextra -Werror -pthread)
make clean      # removes object files
make fclean     # removes object files and the binary
make re         # full rebuild
```

### Run

```sh
./codexion number_of_coders time_to_burnout time_to_compile time_to_debug \
           time_to_refactor number_of_compiles_required dongle_cooldown scheduler
```

All times are in milliseconds; `scheduler` is exactly `fifo` or `edf`.

```sh
./codexion 5 800 200 100 100 7 0 edf     # runs until everyone compiled 7 times
./codexion 4 310 200 100 100 10 0 edf    # infeasible: a coder burns out at 310
./codexion 1 800 200 200 200 5 0 fifo    # one coder, one dongle: burns out
```

Output: one line per state change, `timestamp_in_ms X <state>`, with states
`has taken a dongle`, `is compiling`, `is debugging`, `is refactoring`,
`burned out`. Timestamps are counted from the start of the simulation.

### Input rules (choices left open by the subject)

* Exactly 8 arguments. Each number must be a decimal integer made of
  digits only, optionally preceded by one `+` (`+5` is 5), and must fit in
  an `int`. `-`, a lone `+`, two signs (`+-5`, `++5`), spaces, decimal
  points and hexadecimal are rejected.
* `number_of_coders` must be at least 1. All other numbers may be 0:
  * `time_to_burnout` = 0: a coder that is not compiling burns out at once;
  * `time_to_compile` / `time_to_debug` / `time_to_refactor` /
    `dongle_cooldown` = 0: the phase takes no time;
  * `number_of_compiles_required` = 0: every coder has already compiled
    "at least 0 times", so the simulation ends at once without any output.
* Invalid value: one line `Error: invalid argument <position>: <value>`
  on stderr (the first invalid value in argument order, with its 1-based
  position; an empty argument is shown as `""`), nothing on stdout, exit status 1.
* Wrong number of arguments: one line
  `Error: invalid arguments (usage: ...)` on stderr, nothing on stdout,
  exit status 1.
* Exit status is 0 when the simulation ran, whether it ended by a burnout
  or because every coder compiled enough.
* A compile counts once it is finished: the counter is incremented when the
  coder starts debugging. When the simulation ends because everyone compiled
  enough, no final message is printed.
* With one coder there is one dongle: the coder takes it
  (`has taken a dongle`), can never get a second one, and burns out.
  This case takes its own short path (`lone_coder` in
  `src/thread/coder.c`): the coder's left and right dongle are the same
  one, so the normal path would lock that dongle's mutex twice and hang,
  and would otherwise treat the single dongle as a pair.

### Notes / limitations: output target

The log is written synchronously and serialized: every `write(2)` is done
while holding the mutex that every log line, the `stop` check and the
burnout report also need, so a slow write delays all threads. With many
coders (e.g. 200) and a slow output target, such as a network or shared
folder (WSL's `/mnt/c`, where one write can take about 0.4 ms) or a slow
terminal, the time spent writing the log can delay the simulation enough to
cause burnouts, and late `burned out` lines. When evaluating large numbers
of coders, send the output to a terminal, a pipe (`| cat`), a file on a
local file system, or `/dev/null`.

### Tests

An independent test suite of C programs lives in `test/` (see
`test/README.md`):
`make -C test` (arguments, behaviour, liveness) and `make -C test sanitize`
(AddressSanitizer/LeakSanitizer/UBSan and ThreadSanitizer builds).

## Design overview

* **Threads**: one thread per coder, one monitor thread, and the main thread
  which creates them, opens a start gate, joins them and frees everything.
* **Dongles**: each dongle has a mutex protecting its state: `held`,
  `available_at` (release time + cooldown) and a **binary min-heap** of waiting
  requests (`src/dongle/heap.c`, `src/dongle/heap_operations.c`).
* **Requests**: a coder that wants to compile posts one request, with one
  priority, into the queues of both of its dongles. The priority is
  * `edf`: the burnout deadline `last_compile_start + time_to_burnout`;
  * `fifo`: the arrival number of the request.

  Every request gets an **arrival number** from a global counter, taken
  while both dongles are locked (so the numbers follow the order in which
  requests reach the dongles).
  **Tie-break** (equal deadlines): arrival order, then the smaller coder
  number. The order is total and the policy deterministic once the arrival
  order is fixed.
* **Arbitration by the dongles**: a dongle is granted to the request at the
  top of its heap, once the dongle is on the table and its cooldown has
  elapsed. A coder takes **its two dongles together**, in one critical
  section holding both dongle mutexes, so it needs to be first in both
  queues; otherwise it takes nothing.
* **Start**: every coder requests its dongles at time 0. These initial
  requests are enqueued by the main thread before the start gate opens,
  odd-numbered coders first, then by number (for 5 coders: 1, 3, 5, 2, 4).
  All initial deadlines are equal, so at time 0 the arrival order is that
  order: the first arbitration does not depend on the order in which
  threads happen to start, and neighbours alternate.
* **Waiting**: a coder that cannot take its dongles sleeps on its own event
  (mutex + condition variable + flag). It is woken when one of its two
  neighbours takes or releases dongles (the only events that change its
  dongles or the top of their queues), when the simulation stops, or by a
  timeout at the end of a dongle's cooldown.
* **Logging**: every line is built in a local buffer and written with one
  `write(2)` call while holding the simulation mutex, which also protects
  the `stop` flag. When a coder takes its dongles, its two
  `has taken a dongle` lines and its `is compiling` line (same timestamp)
  are built in one buffer and written with a single `write(2)`.
* **Monitor**: every 0.5 ms it reads, under each coder's state mutex, the
  last compile start; it reports a burnout when
  `now - last_compile_start > time_to_burnout`. Once the simulation has
  stopped (burnout or everyone done), it wakes all coders.
* **End of the compiles**: a coder that finishes a compile prints
  `is debugging` and counts its compile in the same `simulation_mutex`
  section. The coder whose compile completes the required count for everyone
  sets `stop` there, before putting its dongles back, so a neighbour woken by
  that release sees `stop` and prints nothing: the last line is that
  `is debugging`.

## Blocking cases handled

### Deadlock (Coffman conditions)

A deadlock needs four conditions at once: mutual exclusion, hold and wait,
no preemption and circular wait. Dongles are exclusive and cannot be taken
away, so the design removes the other two:

* **No hold and wait on dongles.** A coder never holds one dongle while
  waiting for the other: both are checked and taken in one critical
  section, or none is taken. A waiting coder holds no dongle at all.
* **No circular wait on mutexes.** A coder locks only its two dongle mutexes,
  always lower index first, and never waits on a condition while holding
  them. The other locks follow one fixed order:
  dongle -> simulation (`stop` / output) -> coder state, and
  dongle -> arrival counter. Nobody locks a dongle while holding the
  simulation, state or event mutex, and event mutexes are never held while
  taking another lock.
* **Progress.** The scheduler order is one total order over all waiting
  coders (deadline or arrival number, then arrival, then coder number). The
  coder first in that order among all
  waiting coders is therefore first in both of its queues, and can only be
  waiting for its dongles to be physically free; they are held by compiling
  coders, which release them after `time_to_compile`, plus the cooldown.
  So some coder always makes progress.

### Starvation and liveness under `edf`

With `edf`, the priority of a waiting coder is its burnout deadline. It does
not change while the coder waits, whereas each neighbour that compiles gets
a later deadline. A waiting coder therefore becomes first in its
neighbourhood after a bounded number of neighbour compiles, and from then on
nothing can overtake it: it is served as soon as its two dongles are free
and cooled down.

The tricky race is a coder coming back from refactoring while an urgent
neighbour is waiting for its *other* dongle: the free shared dongle must not
be taken for a whole compile. Because the urgent neighbour's request is
already in the shared dongle's heap, the returning coder is not first there,
so it waits, even if both of its own dongles are on the table. The dongle
stays reserved for the more urgent coder.

The initial requests are enqueued before any thread starts, odd-numbered
coders first, so with equal deadlines non-adjacent coders start together
(1, 3, 5, ...). A first
version without this let thread start-up order decide; with 200 coders
neighbours then formed chains that serialised the first round and a coder
burned out with feasible parameters.

With `fifo`, every dongle serves its requests strictly in arrival order. FIFO
gives no deadline guarantee: it can burn out where `edf` does not.

### Dongle cooldown

When a coder releases its dongles, `available_at` is set to
`release time + dongle_cooldown`. A dongle whose `available_at` is in the future
cannot be granted; the first coder in its queue does a timed wait until that
moment and checks again.

### Precise burnout detection

The monitor polls every 0.5 ms, comparing the current time with each
coder's last compile start, read under the coder's state mutex. The compile
start is recorded in the same critical section that prints `is compiling`,
so the log and the monitor agree on it. Before printing `burned out`, the
monitor checks the deadline again inside the output critical section, so a
coder that printed `is compiling` in the meantime is not reported. Sleeps
(compile, debug, refactor) are timed waits on the coder's event, so they end
as soon as the simulation stops.

### Time representation

All times are kept as nanoseconds in a `long long`, read with
`clock_gettime(CLOCK_REALTIME)`. Nothing is rounded while the program
decides: milliseconds appear only when a log line is printed, and the
`time_to_*` arguments are converted to nanoseconds once, where they are
used. `CLOCK_REALTIME` is used because `pthread_cond_timedwait` interprets
its deadline with that clock by default, and `pthread_condattr_setclock`
(needed for `CLOCK_MONOTONIC`) is not an allowed function. The deadline is
therefore passed to `pthread_cond_timedwait` as it is, only split into a
`timespec`. A signed 64-bit count of nanoseconds since 1970 does not
overflow until April 2262.

### Log serialisation

All output goes through one mutex. Each line is one `write()` of a fully
formatted buffer (the three lines printed when a coder takes its dongles
share one buffer and one `write()`): no stdio buffering, so lines appear immediately even
through a pipe, and never interleave. The timestamp is read inside the
critical section, so timestamps never go backwards. A coder prints
`is debugging` before giving its dongles back, so a neighbour's
`has taken a dongle` never appears before the end of the compile that used
the dongle. The burnout line sets `stop` in the same critical section, and
every other line checks `stop` first, so `burned out` is always the last
line.

## Thread synchronization mechanisms

| Primitive | Protects / used for |
| --- | --- |
| `pthread_mutex_t` per dongle | `held`, `available_at` and the request heap of that dongle |
| `pthread_mutex_t` per coder (`state_mutex`) | `last_start`, shared with the monitor |
| custom event per coder (`pthread_mutex_t` + `pthread_cond_t` + flag) | waking a waiting or sleeping coder (neighbour change, cooldown end, stop) |
| `simulation_mutex` + `gate` (`pthread_cond_t`) | `stop` flag, output, start gate (`started`), `compiles` and `finished_count` |
| `sequence_mutex` | the global arrival counter (request arrival numbers) |

* **Coder <-> coder (dongles)**: a coder checks and takes its dongles only
  while holding both dongle mutexes, so two neighbours can never both see
  the shared dongle as free and take it (no duplicated dongle). After taking
  or releasing, it notifies its two neighbours, outside the dongle locks.
* **Custom event**: the notifier sets `flag = 1` and signals under the event
  mutex; the waiter sleeps with `pthread_cond_wait` or
  `pthread_cond_timedwait` while `flag == 0` and clears it afterwards. A
  notification sent between the coder's decision and its sleep is therefore
  not lost (the flag stays set), and spurious wake-ups only cause another
  check.
* **Coder <-> monitor**: the coder writes `last_start` under
  its `state_mutex`; the monitor reads it under the same mutex, so it never
  sees a half-updated value. The monitor stops the simulation by setting
  `stop` under `simulation_mutex` (in the critical section that prints
  `burned out`), then notifies every coder's event. Coders check `stop`
  under `simulation_mutex` before every log line and in every wait loop, withdraw
  their request and return; the main thread joins all threads before
  destroying the mutexes and freeing memory.
* **Start gate**: threads wait on `gate` until the main thread has created
  all of them, set the start time and posted the initial requests.

Examples of races this prevents:

* Coder 2 releases the dongle it shares with coder 3 while coder 3 is
  deciding. Coder 3 reads the dongle only under its mutex, so it sees either
  "held" (and is woken by the notification that follows the release) or the
  complete released state with its cooldown, never a half-written one.
* Coder 3 starts compiling right at its deadline while the monitor checks
  it. The new `last_start` is written inside the `simulation_mutex` section that
  prints `is compiling`; the monitor re-checks the deadline and prints
  `burned out` in a `simulation_mutex` section too. Either the monitor sees the new
  compile start, or it prints `burned out` first and `is compiling` is never
  printed. The log never shows a coder compiling and then reported as burned
  out for that same deadline.

## Resources

* POSIX threads: `man pthread_mutex_lock`, `man pthread_cond_timedwait`,
  [The Open Group Base Specifications: pthread.h](https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/pthread.h.html)
* E. W. Dijkstra, *Hierarchical ordering of sequential processes* (1971):
  the dining philosophers problem.
* E. G. Coffman, M. Elphick, A. Shoshani, *System Deadlocks* (1971):
  the four necessary conditions for deadlock.
* C. L. Liu, J. W. Layland, *Scheduling Algorithms for Multiprogramming in a
  Hard-Real-Time Environment* (1973): earliest deadline first.
* Cormen, Leiserson, Rivest, Stein, *Introduction to Algorithms*, chapter
  "Heapsort": binary heaps and priority queues.

### Use of AI

An AI assistant (Claude) was used for this repository: to analyse the
subject, to discuss the arbitration design (all-or-nothing acquisition,
strict per-dongle queues, tie-break, start gate), to write the C code, the
Makefile, the test programs and this README, and to run and analyse the
liveness and sanitizer experiments. Every design decision is documented
above so that it can be reviewed and explained.
