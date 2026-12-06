"""The order of build.py's compilers and how many run at once: all the cores, or within a phone's memory.

A compiler's memory grows with the C it is given, and more for the .cro modules' C than for the code.bin's: their
functions are larger (long loops through jump tables). Zig 0.13's clang for Android's arm64 at -O1 on the PC, peak
private memory of MHXX 1.4's C in files of up to 1 MB (MB of C: MB): the code.bin's 0.84: 274, 0.87: 254, 0.89: 288,
0.97: 345; the modules' 1.18: 638, 1.33: 707, 1.37: 704, 1.93: 854. A phone holds less of it resident: on a Moto g06
(4 GB, Android 15), sampled every minute, clang alone held the modules' 1.17: 295, 1.33: 315, 1.37: 307, 1.93: 451, and
a code.bin's 0.9 MB 229 (Zig's driver beside it, 19 MB). The estimate: 100 MB (clang, recomp.h, Zig's driver) and 185
for each MB of the code.bin's C, 210 for the modules' (MODULE_BASE: tools/cro.py's slots), 100 for data (table.c).
With a reserve, compile_all notes the resident memory each file's compilers reached on the phone and says which went
over their estimate, to tune these by.

With a budget (MB: build.py's --mem-budget, from the app through phone_build.py), the largest files go first, and a file
starts only while the estimated memory of the compilers running, its own included, is within the budget, whatever cores
are idle: a smaller file that fits goes ahead of a larger one that doesn't yet. A file whose estimate alone is over the
budget runs by itself, once nothing else runs (the largest are the first, so those run first, one after another).
With a reserve (MB: --mem-reserve, the app's: the system's low-memory threshold and a margin), a file also starts only
while the phone's MemAvailable, less what the compilers running are still to take (their estimates less what they hold
now), keeps the reserve beside it: the memory the phone really has, as it goes, not as it was when the build started
(on a phone of 4 GB the build's start, before the translation pushed other apps out, left a budget of about 550 MB, and
the largest files ran one at a time on one core of eight). Without either it is as it always was: `jobs` at a time, in
the order given.

It changes when a file is compiled and beside which others, never its object; this is why it is not in build_game.py's
ID_FILES (a change here doesn't make the players build their libraries again).
"""
from __future__ import annotations

import concurrent.futures as cf
import os

COST_BASE_MB = 100       # any file: clang, recomp.h, Zig's driver
COST_PER_MB = 185        # and for each MB of the code.bin's C
COST_PER_MB_MODULE = 210  # of the modules' C
COST_PER_MB_DATA = 100   # of a file that isn't a function file (table.c: the function table)
MODULE_BASE = 0x20000000  # tools/cro.py's SLOT_BASE: function files at and after it are the modules'
RECHECK_S = 3            # with a reserve: how often the memory is looked at again


def cost_mb(path: str) -> int:
    """The estimated peak memory (MB) of a compiler of this C file."""
    try:
        size = os.path.getsize(path)
    except OSError:
        size = 0
    stem = os.path.basename(path)[:-2]
    hexa = stem[1:9]
    addr = int(hexa, 16) if stem[:1] == "f" and len(hexa) == 8 and all(c in "0123456789abcdef" for c in hexa) else None
    per = COST_PER_MB_DATA if addr is None else COST_PER_MB_MODULE if addr >= MODULE_BASE else COST_PER_MB
    return COST_BASE_MB + (per * size >> 20)


def _stat(pid: int) -> tuple[int, int] | None:
    """(parent, resident pages) of a process, from Linux's /proc/PID/stat; None when it is gone."""
    try:
        with open(f"/proc/{pid}/stat") as f:
            s = f.read()
        rest = s[s.rindex(")") + 2:].split()
        return int(rest[1]), int(rest[21])
    except (OSError, ValueError, IndexError):
        return None


def _source(pid: int) -> str | None:
    """The C file a compiler process works on (the last argument of its command line that ends in .c)."""
    try:
        with open(f"/proc/{pid}/cmdline", "rb") as f:
            args = f.read().split(b"\0")
    except OSError:
        return None
    return next((os.path.basename(a.decode(errors="replace")) for a in reversed(args) if a.endswith(b".c")), None)


def phone_memory() -> tuple[int, int, dict] | None:
    """(MemAvailable, the resident memory of this process's children and theirs: the compilers, and that memory by the
    C file each works on), in MB, from Linux's /proc (Android's too: an app sees its own processes there); None where
    there is no /proc/meminfo."""
    try:
        with open("/proc/meminfo") as f:
            avail = next(int(line.split()[1]) >> 10 for line in f if line.startswith("MemAvailable:"))
    except (OSError, ValueError, IndexError, StopIteration):
        return None
    me, procs = os.getpid(), {}
    try:
        names = os.listdir("/proc")
    except OSError:
        return avail, 0, {}
    for name in names:
        if name.isdigit():
            p = _stat(int(name))
            if p:
                procs[int(name)] = p
    below, grew = {me}, True
    while grew:
        grew = False
        for pid, (parent, _) in procs.items():
            if parent in below and pid not in below:
                below.add(pid)
                grew = True
    page = os.sysconf("SC_PAGE_SIZE") if hasattr(os, "sysconf") else 4096
    held, by_file = 0, {}
    for pid in below - {me}:
        if pid in procs:
            mb = procs[pid][1] * page >> 20
            held += mb
            src = _source(pid)
            if src:
                by_file[src] = by_file.get(src, 0) + mb
    return avail, held, by_file


def next_file(pending, used: int, running: int, jobs: int, budget_mb: int | None, room_mb: int | None = None) -> int | None:
    """Which of `pending` ((estimate, ...), largest first) to start now, with `running` compilers that take `used` MB
    by their estimates: its index, or None to wait for one to end (or for memory to free). room_mb: what the phone has
    for one more compiler now (with a reserve: compile_all); None, no such limit."""
    if not pending or running >= jobs:
        return None
    if not running:  # (the largest, even one over the budget)
        return 0
    return next((k for k, p in enumerate(pending)
                 if (budget_mb is None or used + p[0] <= budget_mb) and (room_mb is None or p[0] <= room_mb)), None)


def compile_all(todo, run, jobs: int, budget_mb: int | None = None, cost=cost_mb, reserve_mb: int | None = None,
                memory=phone_memory):
    """run(src, obj) for each (src, obj) of todo, on up to `jobs` threads; yields what each returns as it ends.
    budget_mb, reserve_mb: as the module's docstring says (None: no budget, no reserve). memory: () -> (MB the phone
    has available, MB its compilers hold now, {C file's name: MB its compilers hold}) or None (phone_memory)."""
    jobs = max(1, jobs)
    if budget_mb is None and reserve_mb is None:
        with cf.ThreadPoolExecutor(max_workers=jobs) as ex:
            for fut in cf.as_completed([ex.submit(run, s, o) for s, o in todo]):
                yield fut.result()
        return
    pending = sorted(((cost(s), s, o) for s, o in todo), key=lambda p: -p[0])  # (ties keep todo's order)
    if reserve_mb is not None and memory() is None:
        reserve_mb = None  # (no /proc: the budget alone)
    if pending:
        alone = sum(1 for c, _, _ in pending if budget_mb is not None and c > budget_mb)
        print(f"  memory: {f'budget {budget_mb} MB' if budget_mb is not None else 'no budget'}"
              f"{f', {reserve_mb} MB left to the phone' if reserve_mb is not None else ''}; the largest file, "
              f"{os.path.basename(pending[0][1])}, about {pending[0][0]} MB"
              + (f"; {alone} over the budget, each by itself" if alone else ""), flush=True)
    running = {}  # future -> (its estimate, its file)
    peak, top, over, ended = {}, [0, 0, 0], 0, 0   # (with a reserve: what the compilers held at most, to tune by)
    with cf.ThreadPoolExecutor(max_workers=jobs) as ex:
        while pending or running:
            used = sum(c for c, _ in running.values())
            room = None
            if reserve_mb is not None:
                m = memory()
                if m is not None:
                    avail, held, by_file = m[0], m[1], (m[2] if len(m) > 2 else {})
                    for name, mb in by_file.items():
                        peak[name] = max(peak.get(name, 0), mb)
                    if held > top[0]:
                        top[:] = [held, used, len(running)]
                    # (a compiler grows to its estimate: what those running are still to take is spoken for)
                    room = avail - reserve_mb - max(0, used - held)
            while (i := next_file(pending, used, len(running), jobs, budget_mb, room)) is not None:
                c, s, o = pending.pop(i)
                running[ex.submit(run, s, o)] = (c, os.path.basename(s))
                used += c
                if room is not None:
                    room -= c
            done, _ = cf.wait(running, timeout=RECHECK_S if reserve_mb is not None else None,
                              return_when=cf.FIRST_COMPLETED)
            for fut in done:
                c, name = running.pop(fut)
                ended += 1
                if peak.get(name, 0) > c:
                    over += 1
                    if over <= 20:
                        print(f"  {name}: {peak[name]} MB resident at most, over its estimate of {c} MB", flush=True)
                yield fut.result()
    if reserve_mb is not None and peak:
        print(f"  compilers' memory: {top[0]} MB resident at most at once ({top[2]} compilers, estimated {top[1]} MB); "
              f"{over} of {ended} files over their estimate", flush=True)
