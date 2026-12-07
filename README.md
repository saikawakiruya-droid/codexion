*This project has been created as part of the 42 curriculum by <login>.*

# Codexion

## Description

Codexion is a concurrency simulation written in C with POSIX threads.
`number_of_coders` coders sit around a circular table with as many USB
dongles as coders, one dongle between two neighbours. To **compile**, a coder
needs both neighbouring dongles at the same time. After compiling, the coder
puts the dongles back, **debugs**, **refactors**, and tries again. A coder who
has not started a compile within `time_to_burnout` ms of the start of their
previous compile (or of the simulation) **burns out**, which ends the
simulation. The simulation also ends when every coder has compiled at least
`number_of_compiles_required` times.

The goal is to share the dongles without data races or deadlock, with a
`fifo` or `edf` (earliest deadline first) scheduler built on a hand-written
priority queue, while a monitor thread reports a burnout within 10 ms.

## Instructions

### Build

```sh
make        # builds ./codexion
make clean  # removes object files
make fclean # removes object files and the binary
make re     # full rebuild
```

### Run

```sh
./codexion number_of_coders time_to_burnout time_to_compile time_to_debug \
           time_to_refactor number_of_compiles_required dongle_cooldown scheduler
```

All times are in milliseconds; `scheduler` is `fifo` or `edf`.

```sh
./codexion 5 800 200 100 100 7 0 edf   # ends when everyone compiled 7 times
./codexion 4 310 200 100 100 10 0 edf  # parameters too tight: a coder burns out
./codexion 1 800 200 200 200 5 0 fifo  # one dongle only: the coder burns out
./codexion 5 800 200 100 100 7 0 lifo  # invalid scheduler: error, status 1
```

Each line of output is `timestamp_in_ms coder_id state`, where the state is
`has taken a dongle`, `is compiling`, `is debugging`, `is refactoring` or
`burned out`.

### Errors

Every error is one line on stderr, nothing is written to stdout, and the exit
status is 1. The exit status is 0 when the simulation ran, whether it ended
by a burnout or because everyone compiled enough.

| Case | Message |
| --- | --- |
| Not exactly 8 arguments | `Error: invalid arguments (usage: ...)` |
| A number is not a decimal integer that fits in an `int` (letters, `-`, spaces, decimal point, overflow), `number_of_coders` is 0, or `scheduler` is not `fifo`/`edf` | `Error: invalid argument <position>: <value>` |
| Memory, a mutex or a condition variable cannot be created (for example a huge `number_of_coders`) | `Error: initialisation failed` |
| A thread cannot be created (running threads are stopped and joined) | `Error: thread creation failed` |
| The log cannot be written (stdout closed, disk full) | `Error: write failed` |

Special values: `number_of_compiles_required` = 0 ends at once without
output; one coder has one dongle and burns out. If the reader of a pipe goes
away (`| head -1`), the process is killed by `SIGPIPE`.

## Blocking cases handled

### Deadlock prevention (Coffman conditions)

Dongles are exclusive and cannot be taken away, so the design removes the
other two conditions:

* **No hold and wait.** A coder checks and takes both dongles in one critical
  section, or takes none. A waiting coder holds no dongle.
* **No circular wait.** Dongle mutexes are always locked in ascending order,
  and the other mutexes follow one fixed order, so no cycle of waiting locks
  can form.

### Starvation prevention

Each dongle keeps its waiting coders in a binary min-heap. With `edf` the key
is the burnout deadline, with `fifo` it is the arrival order; ties are broken
by arrival order, then by coder number. A coder takes its dongles only when it
is first in both queues. With `edf`, a waiting coder's deadline does not
change while each neighbour that compiles gets a later one, so it eventually
becomes first and cannot be overtaken again.

### Dongle cooldown

When a coder releases its dongles, each is unavailable until
`release time + dongle_cooldown`. The coder waiting for it sleeps until that
moment (timed wait) and checks again.

### Precise burnout detection

A monitor thread checks every coder's last compile start every 0.5 ms and
reports a burnout as soon as `now - last_start > time_to_burnout`, well
inside the 10 ms limit. Sleeps are timed waits, so every thread stops
promptly when the simulation ends.

### Log serialisation

All output goes through one mutex, and each line is written with a single
`write` call, so lines never interleave. The timestamp is read inside the
critical section, so timestamps never go backwards. Once `burned out` is
printed, the `stop` flag is set in the same critical section and nothing
else is printed. If `write` fails, the simulation stops with exit status 1.

## Thread synchronization mechanisms

| Primitive | Used for |
| --- | --- |
| `pthread_mutex_t` per dongle | availability, cooldown and waiting queue of the dongle |
| `pthread_mutex_t` per coder | last compile start, shared with the monitor |
| event per coder (`pthread_mutex_t` + `pthread_cond_t` + flag) | waking a waiting or sleeping coder |
| simulation mutex + `pthread_cond_t` | stop flag, log output, start gate, compile counters |
| `pthread_mutex_t` for a counter | arrival numbers of requests |

* **Coders and dongles.** A dongle is read and changed only while holding its
  mutex, and a coder holds both of its dongle mutexes while deciding, so two
  neighbours can never take the same dongle.
* **Waking coders.** When a coder takes or releases dongles, it signals the
  event of its two neighbours. The flag stays set until the waiter consumes
  it, so a signal sent just before the waiter goes to sleep is not lost.
* **Coders and monitor.** The coder writes its last compile start under its
  mutex and the monitor reads it under the same mutex, so the monitor never
  sees a half-written value. The monitor stops the simulation by setting
  `stop` under the simulation mutex, then wakes every coder; the main thread
  joins all threads before freeing anything.

Examples of races this prevents:

* A coder releases a dongle while its neighbour is deciding. The neighbour
  reads the dongle only under its mutex, so it sees either "held" (and is
  woken by the release) or the complete released state, never a half-updated
  one.
* A coder starts compiling right at its deadline while the monitor checks it.
  The new compile start and the `is compiling` line are written in one
  critical section, and the monitor re-checks in a critical section too, so
  the log never shows a coder compiling after being reported as burned out.

## Resources

* POSIX threads: `man pthread_mutex_lock`, `man pthread_cond_timedwait`
* E. W. Dijkstra, *Hierarchical ordering of sequential processes* (1971):
  the dining philosophers problem.
* E. G. Coffman, M. Elphick, A. Shoshani, *System Deadlocks* (1971):
  the four conditions for deadlock.
* C. L. Liu, J. W. Layland, *Scheduling Algorithms for Multiprogramming in a
  Hard-Real-Time Environment* (1973): earliest deadline first.
* Cormen, Leiserson, Rivest, Stein, *Introduction to Algorithms*: binary
  heaps and priority queues.

### Use of AI

An AI assistant (Claude) was used to analyse the subject, to discuss the
scheduling and deadlock-avoidance design, to review and help write the code,
and to write the test programs and this README.
