# Handover: x64sc segfaults in `mcp_tools_dispatch` (use-after-free via the trap queue)

Status: the crash is fixed upstream. A remaining mainlock bug is fixed on
branch `fix/mainlock-multi-thread` (see "Fix" below). Found on 2026-12-10 while
using the MCP build as a reference for the tanmatsu-c64 emulator. The
diagnosis below was made on the old `mcp-server` branch (2026-06-14).

## Symptom

A client that polls the server (for example `vice_memory_read` once a second,
or pause, read and run in a loop) kills x64sc with SIGSEGV sooner or later.
It crashed five times in one afternoon. It happened in warp, at normal speed,
and with a pause around each read. The last log line is always a tool call,
often cut off in the middle (`MCP-Tools: Handling too`).

## Evidence

All five core dumps (`coredumpctl list x64sc`) have the same stack, on the
emulation thread:

```
#0  mcp_tools_dispatch (tool_name=0x7fb4f8002 <error: Cannot access memory>, params=0x0)
        at src/mcp/mcp_tools.c:295
#1  mcp_trap_handler (addr=<optimized out>, data=0x7fb4f80024e0)
        at src/mcp/mcp_transport.c:357
#2  interrupt_do_trap (cs=..., address=45558) at src/interrupt.c:357
#3  maincpu_mainloop () at src/6510dtvcore.c:1763
```

`tool_name` is `data >> 12` in every dump (`0x7fb4f80024e0 >> 12 == 0x7fb4f8002`).
That is glibc's safe-linking pattern, which it writes into the first word of a
chunk freed to tcache. So the `mcp_trap_request_t` the handler got had
already been freed. The handler is running a request that is already done.

## Cause

`mcp_dispatch_via_trap()` calls `interrupt_maincpu_trigger_trap()` from the
HTTP (libmicrohttpd) thread. The trap queue in `src/interrupt.c` is only meant
to be used from the emulation thread, and nothing guards it:

- `interrupt_maincpu_trigger_trap()` reads `traps_next + traps_count`,
  increments `traps_count`, may `lib_realloc` `trap_func`/`trap_data`, and ORs
  `IK_TRAP` into `global_pending_int`.
- `interrupt_do_trap()`, on the emulation thread, runs the queued traps, then
  sets `traps_next = 0`, `traps_count = 0` and clears `IK_TRAP`.

`dispatch_mutex` allows only one request in flight. Even so, request B's
trigger can run while the emulation thread is still in `interrupt_do_trap()`
for request A. The handler for A has already signalled completion, so the
HTTP thread has freed A and returned. One interleaving that fits the dumps:

1. Main: `traps_this_cycle = 1`, calls A's handler. A completes and signals.
2. HTTP: frees A, sends the response, receives B, and computes
   `this_trap_index = traps_next (0) + traps_count (1) = 1`.
3. Main: `traps_next++`, sees `traps_count (1) > 1` is false, and resets
   `traps_next = 0`, `traps_count = 0`. It clears `IK_TRAP`.
4. HTTP: `traps_count++` makes it 1, sets `IK_TRAP`, and stores B in slot **1**.
5. Next instruction: `interrupt_do_trap()` runs slot `traps_next` = **0**. That
   slot still holds A's handler and A's freed `req`, so A's freed request is
   dispatched.
6. B never runs. Had the process survived, its HTTP request would have timed
   out after 5 s.

Other interleavings give the same result. So do a realloc of `trap_data` while
the main thread indexes it, and the non-atomic `|=` against the main thread's
`&= ~IK_TRAP`.

The `abandoned` flag and the "last accessor frees" ownership in
`mcp_trap_request_t` are correct for the timeout case. They cannot protect
against the queue itself handing the handler a stale pointer.

## Suggested fix

Do not call the trap API from the HTTP thread. Two options:

1. **Dispatch under `mainlock` always** (simplest). The paused path in
   `mcp_dispatch_via_trap()` already does this: `mainlock_obtain()`,
   `mcp_tools_dispatch()`, `mainlock_release()`. The emulation thread yields
   the lock at every vsync (`vsync.c`, `mainlock_yield*`), in warp too, so a
   request waits at most about a frame. This removes the trap, the timeout,
   the `abandoned` bookkeeping and the heap-allocated request. Check first that
   no tool expects to run at an instruction boundary rather than at a vsync.
   `vice_run_until`, `vice_execution_step` and the checkpoint tools are the
   ones to read.
2. **Keep the trap, and trigger it with the lock held**: `mainlock_obtain()`,
   `interrupt_maincpu_trigger_trap()`, `mainlock_release()`, then wait on the
   condition as now. The queue is then only touched while the emulation thread
   is parked in `mainlock_yield`. The tool still runs at an instruction
   boundary.

Either way, add a stress test that loops `vice_memory_read` against a running
machine for a few minutes. Run it under ASan
(`CFLAGS=-fsanitize=address`). Without the fix, ASan should report a
heap-use-after-free in `mcp_trap_handler` well before glibc segfaults.

## Fix

### The crash: fixed upstream

`origin/main` fixed the race in `9753bc58ab fix(mcp): guard the CPU trap
queue against the HTTP thread` (2026-08-25). That is suggested fix 2: the HTTP
thread holds the mainlock while it calls `interrupt_maincpu_trigger_trap()`.
`755a7f696d` and `692c319f56` handle a machine that stops before the trap
runs. Upstream now also runs `vice.execution.pause`, `vice.execution.step`
and `vice.frame.advance` on the HTTP thread under the mainlock. These tools
release and take the lock again while they wait for the machine.

### The mainlock: fixed on `fix/mainlock-multi-thread`

All of this depends on `mainlock_obtain()` from the HTTP thread. Before this
fix, `src/mainlock.c` supported only one thread other than the vice thread:

- `main_lock_obtain_depth` was one shared counter, not per thread. While the
  GTK thread held the lock (every signal handler connected with
  `vice_locking_g_signal_connect()` does), an HTTP thread saw depth > 0 and
  returned from `mainlock_obtain()` without the lock. It then ran against
  emulator state while the GTK thread did too. Its `mainlock_release()` could
  later unlock a mutex that another thread held.
- `ui_is_waiting` was a flag, not a count. With two waiters, the first one
  to wake cleared it. The vice thread then stopped handing the lock over, and
  the second waiter blocked until another thread waited too, or for ever.
- The condition waits had no predicate. After a spurious wake-up,
  the vice thread could race the waiter for `main_lock` again.

The fix, in `src/mainlock.c` only:

- The lock records its owner thread. Only the owner's nested
  `mainlock_obtain()` is counted as recursive. Any other thread waits.
- Waiters are counted. `mainlock_yield_begin()` sets a grant and
  broadcasts. The first waiter to see the grant takes it and the lock. The
  vice thread waits until `ui_has_lock` is set. Each yield serves one waiter,
  as before.
- `mainlock_release()` from a thread that does not hold the lock logs an
  error and does nothing.
- On shutdown, `consider_exit()` wakes all waiters, not one.

Lock stress test (one vice thread that yields, N clients that obtain the lock
recursively, and a check that no two threads are inside at once):

| `mainlock.c`       | clients | result                                 |
|--------------------|---------|----------------------------------------|
| `origin/main`      | 1       | 41282 entries, 0 overlaps              |
| `origin/main`      | 2       | hangs (killed after 20 s)              |
| `origin/main`      | 3       | hangs (killed after 30 s)              |
| this branch        | 3       | 92348 entries in 5 s, 0 overlaps       |
| this branch        | 8       | 394193 entries in 20 s, 0 overlaps     |
| this branch, TSan  | 3       | 151229 entries in 10 s, no TSan report |

In x64sc (`origin/main` build, Xvfb), each run lasted 5 minutes. In each
run, a script sent MCP calls back to back. At the same time, xdotool sent key
presses and mouse moves to the VICE window, so GTK handlers took the mainlock
too. The keys did reach the emulator (typed characters appeared on screen).

| x64sc build                  | load                 | result                      |
|------------------------------|----------------------|-----------------------------|
| this branch                  | memory read, warp    | 136290 calls, 0 errors      |
| this branch                  | memory read, normal  | 60076 calls, 0 errors       |
| this branch                  | pause, read, run     | 4257 rounds, 0 errors       |
| `origin/main` `mainlock.c`   | memory read, warp    | 126731 calls, 0 errors      |
| `origin/main` `mainlock.c`   | memory read, normal  | 54404 calls, 0 errors       |
| `origin/main` `mainlock.c`   | pause, read, run     | 4217 rounds, 0 errors       |

The unfixed build did not fail under this load either. GTK key and mouse
handlers hold the lock only briefly, so two threads seldom wait at the same
time. The lock-level test above shows the failure. The in-app runs show that
the fix causes no regression.

### Not used: a hand-off slot

On the old `mcp-server` base, an earlier fix kept the HTTP thread away from
the trap queue completely. The HTTP thread put the request in a one-entry
slot, and `vsync_do_end_of_line()` moved it into the trap queue on the vice
thread. It passed 390754 calls in 5 min in warp, 77042 at normal speed, and
7981 pause, read and run rounds, with no crash. It does not fit
`origin/main`, where tools must wait on the HTTP thread while the machine
runs. It is kept in the stash "mcp-server WIP: regenerated autotools files +
trap hand-off fix (old base)".

## Reproducer

```bash
Xvfb :99 -screen 0 1024x768x24 &
DISPLAY=:99 vice/build-test-with-mcp/src/x64sc -mcpserver -warp &
python3 - <<'EOF'
import json, time, urllib.request
def call(name, **args):
    req = {"jsonrpc": "2.0", "id": 1, "method": "tools/call",
           "params": {"name": name, "arguments": args}}
    r = urllib.request.urlopen(urllib.request.Request(
        "http://127.0.0.1:6510/mcp", json.dumps(req).encode(),
        {"Content-Type": "application/json"}), timeout=60)
    return json.load(r)
n = 0
while True:
    call("vice_memory_read", address="$0400", size=8)
    n += 1
    if n % 1000 == 0: print(n, flush=True)
EOF
```

In the session that found it, one crash came after only nine reads at one per
second, while a demo was loading over the true-drive 1541. Back-to-back calls
with no sleep hit it sooner: in warp, the unfixed build segfaulted after 105
calls.

## Before the fix

Every tool went through the same path, so no call was safe. Polling
`vice_display_screenshot` once a second did survive two runs of 60+ calls
each. That is probably luck, plus each call taking long and coming rarely.
Poll as rarely as possible and read memory once when you get there.
tanmatsu-c64's `CLAUDE.md` describes that workaround.
