# Systems Programming in C (Linux)

Three low-level projects from the *Systèmes d'exploitation et programmation concurrente* course at Ensimag (Grenoble INP), built by a team of 2:

| Project | Topic | Key concepts |
|---|---|---|
| [`ensishell`](#ensishell-a-unix-shell) | A Unix shell | `fork`/`exec`, pipes, redirections, signals, job control, resource limits |
| [`ensimalloc`](#ensimalloc-a-memory-allocator) | A memory allocator | `mmap`, free lists, buddy allocation, block integrity checks |
| [`ensithreads`](#ensithreads-a-multithreaded-video-player) | A multithreaded video player | POSIX threads, mutexes, condition variables, producer/consumer |

Each project starts from a course skeleton (build system, command parser, codec glue, test suites) written by the teaching staff under GPLv3. The parts described below are our implementation.

---

## ensishell: a Unix shell

An interactive shell with GNU Readline history and an embedded Scheme interpreter (Guile).

**Features**
- Execution of external commands with `fork` + `execvp`, with an error message and exit code 127 when a command does not exist.
- **Pipelines of any length** (`cmd1 | cmd2 | ... | cmdN`): N-1 pipes are created up front, each child connects its stdin/stdout with `dup2`, and every unused descriptor is closed so that readers receive EOF.
- **Redirections** `< file` and `> file` (created with mode 0644 and truncated), with error reporting on open failure.
- **Background jobs** (`&`) and a `jobs` builtin. A whole pipeline is tracked as one job, with all its PIDs.
- **Completion time**: when a background job finishes, the shell prints how long it ran.
- **CPU time limit**: `ulimit N` applies `setrlimit(RLIMIT_CPU)` to every command launched afterwards (soft limit N s, hard limit N+5 s).
- **Scheme integration**: lines starting with `(` are evaluated by Guile, and `(executer "ls | wc -l")` runs a shell command from Scheme.

**Design notes**
- Terminated background processes are reaped by a `SIGCHLD` handler. It only waits for PIDs registered as jobs (never `waitpid(-1)`), so it cannot steal the exit status of a foreground command that the main loop is waiting for.
- The job list is shared between the main loop and the signal handler. `SIGCHLD` is masked with `sigprocmask` while the main loop modifies it, and also during `fork` so that a very short job cannot terminate before it is registered.
- The handler only uses async-signal-safe operations (`waitpid`, `write`). Finished jobs are moved to a separate list and freed by the main loop before the next prompt.

**Build and run**
```bash
sudo apt install build-essential cmake libreadline-dev guile-3.0-dev ruby
gem install minitest          # for the test suite

cd ensishell && mkdir build && cd build
cmake .. && make
./ensishell
```
```
ensishell>seq 1 100 | grep 7 | wc -l
19
ensishell>sleep 2 | cat &
ensishell>jobs
[0] 4242 sleep 2 | cat &
ensishell>
[terminé] sleep 2 | cat & (temps écoulé : 2.003 s)
```
Tests (Ruby + PTY, covering prompt, fork/exec, redirections and jobs): `make test`.

---

## ensimalloc: a memory allocator

A `malloc`/`free` replacement (`emalloc`/`efree`) built directly on `mmap`, with three allocation strategies depending on the requested size.

| Size | Strategy |
|---|---|
| ≤ 64 B | **Small**: fixed 96-byte chunks taken from a singly linked free list. The pool is carved from an `mmap` region whose size doubles at each refill. |
| 65 B to 128 KiB | **Medium**: **buddy allocator**. Blocks are powers of two, with one free list per size (the `TZL` table). An allocation takes the smallest free block that fits and splits it in halves down to the right size. A free coalesces the block with its buddy (`address XOR size`) as long as the buddy is free. The pool grows by doubling, as many times as a large request needs, and each region is aligned on its own size so buddy addresses stay valid. |
| ≥ 128 KiB | **Large**: one dedicated `mmap` per allocation, released with `munmap`. |

**Block marking and integrity check**: every block carries 16 bytes of metadata at each end: its total size and a 64-bit magic number derived from its address with Knuth's MMIX linear congruential generator. The two low bits of the magic encode the block kind (small, medium or large). On `efree`, the head and tail markers must match, which detects buffer overflows and invalid pointers, and the kind tells which strategy must release the block.

**Build and test**
```bash
sudo apt install build-essential cmake libgtest-dev

cd ensimalloc && mkdir build && cd build
cmake .. && make
ctest --output-on-failure    # Google Test suites: marking, small/medium/large, buddy, pool growth
./memshell                   # interactive shell to allocate and free blocks by hand
```
The library is compiled with `-Wall -Werror`, GCC's static analyzer (`-fanalyzer`) and UBSan.

---

## ensithreads: a multithreaded video player

A player for Ogg files containing a Theora video stream and a Vorbis audio stream, rendered with SDL2.

**Thread architecture**

```
           ┌──────────────────┐
 file.ogv ─┤ vorbis reader    ├──► SDL audio queue (kept ~1 s ahead)
           └──────────────────┘
           ┌──────────────────┐   bounded buffer    ┌──────────────────┐
 file.ogv ─┤ theora reader    ├──► of 30 frames ───►│ display (draw2SDL)│──► SDL window
           │ (producer)       │   mutex + 2 conds   │ (consumer)       │
           └──────────────────┘                     └──────────────────┘
```

**Synchronization**
- **Window handshake**: the theora reader learns the frame size from the first decoded image and passes it to the display thread, which creates the window and the textures. Each step waits on a condition variable guarded by a mutex, inside a `while` loop to handle spurious wakeups.
- **Producer/consumer**: decoded frames go through a circular buffer of 30 textures. The producer blocks when the buffer is full, the consumer when it is empty, using one mutex and two condition variables.
- **Shared stream table**: the hash table mapping Ogg serial numbers to decoder states is read and written by several threads and is protected by a mutex.
- **A/V timing**: each frame carries its presentation date, and the display thread sleeps until that date relative to the start of the audio.
- **Clean shutdown**: end of file or window close calls `signalerFin()`, which sets an atomic flag under each mutex and broadcasts every condition variable. No thread stays blocked, and `main` joins all of them.

**Build and run**
```bash
sudo apt install build-essential cmake libsdl2-dev libogg-dev libvorbis-dev libtheora-dev

cd ensithreads && mkdir build && cd build
cmake .. && make

# generate a sample video if you don't have one
ffmpeg -f lavfi -i testsrc=size=320x240:rate=25 -f lavfi -i sine=frequency=440 \
       -t 10 -c:v libtheora -c:a libvorbis sample.ogv
./ensivideo sample.ogv
```
`ctest` runs a [Coccinelle](https://coccinelle.gitlabpages.inria.fr/website/) check for common pthread mistakes in the synchronization code (requires `spatch`). The `warmup/` folder contains a first exercise: 10 threads incrementing a counter in a monitor, in C (pthreads) and C++ (`std::thread`).

---

## Repository structure
```
├── ensishell/     src/ (shell), tests/ (Ruby PTY tests)
├── ensimalloc/    src/ (allocator, memshell), tests/ (Google Test)
├── ensithreads/   src/ (player, synchronization), tests/, warmup/
└── LICENSE        GPLv3, like the course skeletons
```

## License
GPLv3 or later. The course skeletons are © Grégory Mounié and Simon Nieuviarts (Ensimag), distributed under GPLv3+.
