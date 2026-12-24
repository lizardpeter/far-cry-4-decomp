#!/usr/bin/env python3
"""Every interleaving of the wake-up protocol of enhanced/threads/wakeone.h, on small cases.

    python3 tests/enhanced/native/model.py

Each worker and scheduler is a little program whose steps are the protocol's shared reads and writes. From the start all
orders of steps are followed. A state in which nothing can go on although tasks are left is a task that nobody was woken
for: the game would hang there. Interleavings that a stress test meets once in a day are all here. What this can't show is
the processor's own reordering; wakeone.h says why the locked operations rule that out.

The same search over broken variants has to find such a state, or it would prove nothing.
"""
import sys

SLEEPING, RUNNING, INCOMING = range(3)


def explore(masks, tasks, first, workers, variant=None, limit=3_000_000):
    """`masks`: who serves each queue. `tasks`: {name: (queue, names of the tasks it schedules and then
    waits for[, names of others' tasks it waits for too])}.
    `first`: what each scheduler outside the pool schedules. All workers start asleep but for those in `workers`' awake set.
    Returns (states seen, a stuck state or None)."""
    count, awake = workers
    serves = [[q for q, m in enumerate(masks) if m >> w & 1] for w in range(count)]
    wake = lambda q, then: ("wake", q, count - 1, 0, then)  # noqa: E731

    def step(thread, me, s):
        """The states after the thread's next step, or none if it has to wait."""
        state, event, queues, pending, done, pcs = s
        pc = pcs[thread]

        def to(pc, state=state, event=event, queues=queues, pending=pending, done=done):
            return (state, event, queues, pending, done, pcs[:thread] + (pc,) + pcs[thread + 1:])

        def put(t, i, v):
            return t[:i] + (v,) + t[i + 1:]
        op = pc[0]
        if op == "wake":  # WakeOne: its loop over workers, in steps
            _, q, i, sub, then = pc
            if i < 0:
                return to(then)
            if sub == 0:
                skip = not masks[q] >> i & 1 or state[i] == INCOMING or (variant == "no flag" and state[i] == RUNNING)
                return to(("wake", q, i - 1, 0, then) if skip else ("wake", q, i, 1, then))
            if sub == 1:
                was = state[i]
                return to(("wake", q, i, 2, then) if was == SLEEPING else ("wake", q, i - 1, 0, then), state=put(state, i, INCOMING))
            return to(then, event=put(event, i, 1))
        if op == "schedule":  # tasks one after another, then `then`
            _, names, sub, then = pc
            if not names:
                return to(then)
            q = tasks[names[0]][0]
            if sub == 0:
                return to(("schedule", names, 1, then), pending=put(pending, q, pending[q] + 1))
            rest = ("schedule", names[1:], 0, then)
            if variant == "wake first":  # before the task is in the queue
                if sub == 1:
                    return to(wake(q, ("schedule", names, 2, then)))
                return to(rest, queues=put(queues, q, queues[q] + (names[0],)))
            return to(wake(q, rest), queues=put(queues, q, queues[q] + (names[0],)))
        if op == "search":
            _, k = pc
            if k == len(serves[me]):
                return to(("sleep",))
            q = serves[me][k]
            if pending[q] and queues[q]:
                return to(("count", queues[q][0], q), queues=put(queues, q, queues[q][1:]))
            return to(("search", k + 1))
        if op == "count":
            _, name, q = pc
            return to(("chain", name, 0), pending=put(pending, q, pending[q] - 1))
        if op == "chain":  # ExecuteJob: another worker for each queue that isn't empty
            _, name, k = pc
            if k == len(serves[me]) or variant == "no chain":
                return to(("schedule", tasks[name][1], 0, ("wait", name)))
            q, after = serves[me][k], ("chain", name, k + 1)
            return to(wake(q, after) if pending[q] else after)
        if op == "wait":
            name = pc[1]
            if not set(tasks[name][1] + (tasks[name][2:] or ((),))[0]) <= done:
                return None
            return to(("search", 0), done=done | {name})
        if op == "sleep":
            if state[me] == RUNNING or variant == "sleep always":
                return to(("event",), state=put(state, me, SLEEPING))
            return to(("awake",))
        if op == "event":
            return to(("awake",), event=put(event, me, 0)) if event[me] else None
        if op == "awake":
            return to(("search", 0), state=put(state, me, RUNNING))
        return None

    start = (tuple(RUNNING if w in awake else SLEEPING for w in range(count)), (0,) * count, ((),) * len(masks), (0,) * len(masks),
             frozenset(), tuple(("search", 0) if w in awake else ("event",) for w in range(count)) +
             tuple(("schedule", names, 0, ("end",)) for names in first))
    seen, todo = {start}, [start]
    while todo:
        s = todo.pop()
        moved = False
        for thread in range(len(s[5])):
            after = step(thread, thread, s)
            if after is not None:
                moved = True
                if after not in seen:
                    seen.add(after)
                    todo.append(after)
        if not moved and len(s[4]) != len(tasks):
            return len(seen), s
        if len(seen) > limit:
            sys.exit("too many states: make the case smaller")
    return len(seen), None


CASES = {
    # All workers may run the jobs, only worker 0 the game loop, which waits for its jobs.
    "a task of worker 0 that waits for a job": ([0b01, 0b11], {"loop": (0, ("job",)), "job": (1, ())}, [("loop",)], (2, ())),
    "the same with one awake": ([0b01, 0b11], {"loop": (0, ("job",)), "job": (1, ())}, [("loop",)], (2, (1,))),
    "a job of its own while somebody schedules another": (
        [0b01, 0b11], {"loop": (0, ("job",)), "job": (1, ()), "other": (1, ())}, [("loop",), ("other",)], (2, ())),
    "a task that waits for the very job its worker was woken for": (
        [0b10, 0b11], {"loop": (0, (), ("job",)), "job": (1, ())}, [("job", "loop")], (2, ())),
    "two loops and their jobs": (
        [0b001, 0b010, 0b111], {"loop": (0, ("a",)), "render": (1, ("b",)), "a": (2, ()), "b": (2, ())}, [("loop", "render")], (3, ())),
    "jobs for all but worker 0": (
        [0b001, 0b110], {"loop": (0, ("a", "b")), "a": (1, ()), "b": (1, ())}, [("loop",)], (3, ())),
    "a job that waits, met by a worker woken for another": (
        [0b11, 0b11], {"outer": (0, ("inner",)), "inner": (1, ())}, [("outer",)], (2, (0, 1))),
    "two schedulers": ([0b11], {"a": (0, ()), "b": (0, ()), "c": (0, ())}, [("a", "b"), ("c",)], (2, ())),
}


def main():
    failures = 0
    total = 0
    for name, case in CASES.items():
        states, stuck = explore(*case)
        total += states
        if stuck:
            failures += 1
            print(f"FAIL  {name}: stuck in {stuck}")
    for variant in ("no flag", "no chain", "wake first", "sleep always"):
        if not any(explore(*case, variant=variant)[1] for case in CASES.values()):
            failures += 1
            print(f"FAIL  the variant '{variant}' should get stuck somewhere")
    print(f"{len(CASES)} cases, {total} states, {failures} failure(s)")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
