#!/usr/bin/env python3
"""Map code and data addresses between two versions of the game.

The project's tables (config/functions.tsv, extra_entries.txt, hooks.txt, tunables.txt) and the
port's own addresses (config/port_addresses.txt) hold USA v1.3.0 addresses. Another version built
from the same source has its functions a little further along .text where code before them
changed: EUR v1.1.0 only there (its .rodata/.data/.bss layout is the same), USA v0.1.0 (the base
game, which Heavenfall's web installer builds on) in its data too, where an object was added or
grew. This tool finds, from both dumps, where each function went and writes the result as a short
list of shift intervals: USA addresses in [start, end) are at address + shift in the other
version. The list holds addresses only (no game data), so it is committed (config/shifts/) and
build_game.py applies it with only the other version's dump.

How a function is matched: the functions whose first 16 bytes occur exactly once in the other
code are anchors; the longest run of anchors in increasing order gives the candidate shifts
around each function, and a function is mapped when its bytes equal the other code's at one
of them, branch offsets that leave the function and code and data pointers set aside. Those
set-aside branches and pointers are then checked: each must land on the mapped address of its
target.

A version whose .rodata, .data or .bss differ gets a `data` section as well: the data addresses
that the matched functions' literal pools hold, in both versions, give each such address a
shift; neighbours with the same shift make an interval, and where two intervals with different
shifts meet in .rodata or .data the bytes of both dumps place the boundary. An address between
two such intervals in .bss (no bytes to compare) has no translation. A function whose data
pointers disagree with the intervals is dropped, as one whose branches disagree is.

MHXX and MH Generations (config/shifts/xx10_from_xx14.txt, gen_from_xx14.txt: XX v1.4's addresses
in XX v1.0 and in Generations): their .cro modules get a `modules` section, matched module by
module the same way at their slots (tools/cro.py), and an `entries` section holds single function
starts whose code differs, known from the calls of the matched functions or from the same class's
vtable slot (tools/mt_vtables.py; it also overrides a lookalike the bytes matched). `tables` then
writes one version's hooks.txt and tunables.txt for the other (see Shifts).

usage: version_map.py build --src-exheader A/exheader.bin --src-code A/code.bin \\
           --dst-exheader B/exheader.bin --dst-code B/code.bin \\
           [--functions config/functions.tsv] [--name "EUR v1.1.0"] -o config/shifts/eur_v110.txt
           [--src-romfs <dumps> --dst-romfs <dumps> --src-modules modules_MasterRelease [--dst-modules ...]]
           [--src-vtables config/xx/mt_vtables.tsv --dst-vtables config/xx10/mt_vtables.tsv] [--data-delta N]
       version_map.py translate config/shifts/eur_v110.txt 0x002951fc ...
       version_map.py tables config/shifts/xx10_from_xx14.txt config/xx config/xx10
"""
from __future__ import annotations

import argparse
import bisect
import collections
import hashlib
import os
import struct
import sys
from dataclasses import dataclass, replace

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_function_table as bft  # noqa: E402
import codebin2elf  # noqa: E402
import exheader as exh  # noqa: E402

ANCHOR_BYTES = 16
MAX_POINTER_DELTA = 0x10000   # a code pointer that moved further than this isn't the same pointer
MAX_DATA_DELTA = 0x10000      # nor a data pointer


@dataclass(frozen=True)
class Image:
    base: int
    code: bytes
    text_end: int   # absolute
    # [start, end) of the data the code points to (.rodata to the end of .bss): a pointer there may
    # differ between two versions whose data moved. (0, 0): data pointers must be equal, as before.
    data: tuple[int, int] = (0, 0)
    # [start, end) of that data that has bytes in `code` (.rodata and .data, not .bss)
    initialized: tuple[int, int] = (0, 0)
    # the data's segments, (start, end, end of their bytes): .rodata, and .data with .bss after it
    segments: tuple[tuple[int, int, int], ...] = ()
    # how far a data pointer may have moved and still be the same one (a module's words point into the code.bin and
    # the other modules, which move further than one game's data between two versions)
    data_delta: int = MAX_DATA_DELTA

    def in_text(self, addr: int) -> bool:
        return self.base <= (addr & ~1) < self.text_end

    def in_data(self, addr: int) -> bool:
        return self.data[0] <= addr < self.data[1]

    def word(self, addr: int) -> int | None:
        off = addr - self.base
        if addr & 3 or off < 0 or off + 4 > len(self.code):
            return None
        return struct.unpack_from("<I", self.code, off)[0]


@dataclass(frozen=True)
class Function:
    addr: int
    size: int
    thumb: bool


class Shifts:
    """Sorted, non-overlapping intervals [start, end) of source .text with their shift, and, for a
    version whose data moved too, the same for its data (.rodata to the end of .bss).

    MHXX and MH Generations add two sections. `modules`: the same intervals for the code of the .cro
    modules at their slots (tools/cro.py), module by module. `entries`: single function starts whose
    code differs between the two versions (so no interval holds them) but whose place is known some
    other way: `calls` (a function both versions have alike calls it there) or `vtable` (the same
    class's same slot, tools/mt_vtables.py). Only that address translates, not the code after it: a
    hook point can move with it, a tunable cannot, and the hook's handler has to be checked against
    the other version's code."""

    def __init__(self, intervals: list[tuple[int, int, int]], text: tuple[int, int] | None = None,
                 header: list[str] | None = None, data_intervals: list[tuple[int, int, int]] | None = None,
                 data: tuple[int, int] | None = None, modules: tuple[int, int] | None = None,
                 module_intervals: list[tuple[int, int, int]] | None = None,
                 entries: dict[int, tuple[int, str]] | None = None):
        self.intervals = sorted(intervals)
        self.starts = [s for s, _, _ in self.intervals]
        # source .text [base, end): addresses outside it (and outside `data`) are the same in both
        self.text = text
        self.header = header or []
        self.data = data   # source [.rodata, end of .bss) when the data moved, else None
        self.data_intervals = sorted(data_intervals or [])
        self.data_starts = [s for s, _, _ in self.data_intervals]
        self.modules = modules   # source [first slot, end of the last module): every module's code
        self.module_intervals = sorted(module_intervals or [])
        self.module_starts = [s for s, _, _ in self.module_intervals]
        self.entries = dict(entries or {})   # source function start (no Thumb bit) -> (its address there, how)

    def _code(self, a: int) -> int | None:
        if self.modules and self.modules[0] <= a < self.modules[1]:
            starts, intervals = self.module_starts, self.module_intervals
        else:
            starts, intervals = self.starts, self.intervals
        i = bisect.bisect_right(starts, a) - 1
        if i >= 0 and a < intervals[i][1]:
            return a + intervals[i][2]
        return None

    def translate(self, addr: int) -> int | None:
        """The other version's address, or None for a .text address (or one in data that moved) in
        no interval. A code address keeps its Thumb bit; a data address is a byte address."""
        if self.data and self.data[0] <= addr < self.data[1]:
            i = bisect.bisect_right(self.data_starts, addr) - 1
            if i >= 0 and addr < self.data_intervals[i][1]:
                return addr + self.data_intervals[i][2]
            return None
        thumb, a = addr & 1, addr & ~1
        in_modules = bool(self.modules) and self.modules[0] <= a < self.modules[1]
        if self.text and not self.text[0] <= a < self.text[1] and not in_modules:
            return addr
        # (an entry first: the vtable may place a function that the bytes put at a lookalike's, a destructor that
        # differs from its neighbour's only in the vtable it stores)
        t = self.entries[a][0] & ~1 if a in self.entries else self._code(a)
        return None if t is None else t | thumb

    def how(self, addr: int) -> str | None:
        """How a code address was mapped: "code" (the same code around it), "calls" or "vtable" (that
        function start only), or None."""
        a = addr & ~1
        if a in self.entries:
            return self.entries[a][1]
        return "code" if self._code(a) is not None else None

    def translate_keys(self, table: dict[int, object]) -> tuple[dict[int, object], list[int]]:
        """A table keyed by address, re-keyed; and the keys that have no mapping."""
        out, missing = {}, []
        for a, v in table.items():
            t = self.translate(a)
            if t is None:
                missing.append(a)
            else:
                out[t] = v
        return out, sorted(missing)

    def dumps(self) -> str:
        lines = [f"# {h}" for h in self.header]
        if self.text:
            lines.append(f"text 0x{self.text[0]:08x} 0x{self.text[1]:08x}")
        lines += [f"0x{s:08x} 0x{e:08x} {d:+#x}" for s, e, d in self.intervals]
        if self.data:
            lines.append(f"data 0x{self.data[0]:08x} 0x{self.data[1]:08x}")
            lines += [f"0x{s:08x} 0x{e:08x} {d:+#x}" for s, e, d in self.data_intervals]
        if self.modules:
            lines.append(f"modules 0x{self.modules[0]:08x} 0x{self.modules[1]:08x}")
            lines += [f"0x{s:08x} 0x{e:08x} {d:+#x}" for s, e, d in self.module_intervals]
        if self.entries:
            lines.append("entries")
            lines += [f"0x{s:08x} 0x{d:08x} {how}" for s, (d, how) in sorted(self.entries.items())]
        return "\n".join(lines) + "\n"

    @classmethod
    def loads(cls, text: str) -> "Shifts":
        intervals, rng, header = [], None, []
        data_intervals, data = [], None
        module_intervals, modules, entries = [], None, {}
        current = intervals
        for line in text.splitlines():
            if line.startswith("#"):
                header.append(line[1:].strip())
                continue
            parts = line.split()
            if not parts:
                continue
            if parts[0] == "text":
                rng = (int(parts[1], 16), int(parts[2], 16))
                current = intervals
            elif parts[0] == "data":
                data = (int(parts[1], 16), int(parts[2], 16))
                current = data_intervals
            elif parts[0] == "modules":
                modules = (int(parts[1], 16), int(parts[2], 16))
                current = module_intervals
            elif parts[0] == "entries":
                current = None
            elif current is None:
                entries[int(parts[0], 16)] = (int(parts[1], 16), parts[2])
            else:
                current.append((int(parts[0], 16), int(parts[1], 16), int(parts[2], 16)))
        return cls(intervals, rng, header, data_intervals, data, modules, module_intervals, entries)

    @classmethod
    def load(cls, path: str) -> "Shifts":
        with open(path, encoding="utf-8") as f:
            return cls.loads(f.read())


# ── comparing code ─────────────────────────────────────────────────────────

def _arm_branch(w: int) -> bool:
    """B, BL or BLX (immediate)."""
    return (w & 0x0E000000) == 0x0A000000


def _arm_target(w: int, pc: int) -> int:
    imm = w & 0xFFFFFF
    imm -= (imm & 0x800000) << 1
    target = pc + 8 + (imm << 2)
    if (w >> 28) == 0xF:   # BLX: to Thumb, H bit gives the halfword
        target |= ((w >> 24) & 1) << 1 | 1
    return target & 0xFFFFFFFF


def _thumb_bl(h1: int, h2: int) -> bool:
    return (h1 & 0xF800) == 0xF000 and (h2 & 0xE800) == 0xE800


def _thumb_bl_target(h1: int, h2: int, pc: int) -> int:
    off = ((h1 & 0x7FF) << 12) | ((h2 & 0x7FF) << 1)
    off -= (off & 0x400000) << 1
    target = pc + 4 + off
    return (target | 1) if h2 & 0x1000 else (target & ~3)   # BL stays Thumb, BLX goes to ARM


def _thumb_b_target(h: int, pc: int) -> int | None:
    if (h & 0xF800) == 0xE000:            # B (unconditional)
        off = (h & 0x7FF) << 1
        off -= (off & 0x800) << 1
    elif (h & 0xF000) == 0xD000 and (h & 0x0F00) < 0x0E00:   # B<cond>
        off = (h & 0xFF) << 1
        off -= (off & 0x100) << 1
    else:
        return None
    return pc + 4 + off


def _pointer_pair(src: Image, dst: Image, wu: int, we: int) -> bool:
    if src.in_data(wu) and dst.in_data(we):   # (only when the images say where their data is)
        return (wu & 3) == (we & 3) and abs(we - wu) < src.data_delta
    return (src.in_text(wu) and dst.in_text(we) and (wu & 1) == (we & 1)
            and abs(we - wu) < MAX_POINTER_DELTA)


def compare(src: Image, dst: Image, sa: int, da: int, size: int, thumb: bool) -> list[tuple[int, int]] | None:
    """Whether `size` bytes at sa (source) and da (destination) are the same code once
    branches out of the range and code (and data) pointers are set aside. Returns those set-aside
    (source target, destination target) pairs, or None if the code differs. A branch
    inside the range must keep its offset within it."""
    so, do = sa - src.base, da - dst.base
    if so < 0 or do < 0 or so + size > len(src.code) or do + size > len(dst.code):
        return None
    s, d = src.code, dst.code
    pairs: list[tuple[int, int]] = []

    def branch(tu: int, te: int) -> bool:
        if sa <= (tu & ~1) < sa + size:
            return (te & ~1) - da == (tu & ~1) - sa
        pairs.append((tu, te))
        return True

    k = 0
    if not thumb:
        while k + 4 <= size:
            wu = struct.unpack_from("<I", s, so + k)[0]
            we = struct.unpack_from("<I", d, do + k)[0]
            if _arm_branch(wu) and _arm_branch(we) and (wu >> 24) == (we >> 24):
                if not branch(_arm_target(wu, sa + k), _arm_target(we, da + k)):
                    return None
            elif wu != we:
                if not _pointer_pair(src, dst, wu, we):
                    return None
                pairs.append((wu, we))
            k += 4
        return pairs if s[so + k:so + size] == d[do + k:do + size] else None
    while k + 2 <= size:
        hu = struct.unpack_from("<H", s, so + k)[0]
        he = struct.unpack_from("<H", d, do + k)[0]
        if k + 4 <= size:
            hu2 = struct.unpack_from("<H", s, so + k + 2)[0]
            he2 = struct.unpack_from("<H", d, do + k + 2)[0]
            if _thumb_bl(hu, hu2) and _thumb_bl(he, he2) and (hu2 & 0x1000) == (he2 & 0x1000):
                if not branch(_thumb_bl_target(hu, hu2, sa + k), _thumb_bl_target(he, he2, da + k)):
                    return None
                k += 4
                continue
        if hu != he:
            tu, te = _thumb_b_target(hu, sa + k), _thumb_b_target(he, da + k)
            if tu is not None and te is not None and (hu & 0xFF00 if hu & 0xF000 == 0xD000 else 0xE000) == \
                    (he & 0xFF00 if he & 0xF000 == 0xD000 else 0xE000):
                if not branch(tu | 1, te | 1):
                    return None
                k += 2
                continue
            if k % 4 == 0 and k + 4 <= size:   # a literal word holding a code pointer
                wu = struct.unpack_from("<I", s, so + k)[0]
                we = struct.unpack_from("<I", d, do + k)[0]
                if _pointer_pair(src, dst, wu, we):
                    pairs.append((wu, we))
                    k += 4
                    continue
            return None
        k += 2
    return pairs if s[so + k:so + size] == d[do + k:do + size] else None


# ── building the map ───────────────────────────────────────────────────────

def _anchors(src: Image, dst: Image, funcs: list[Function]) -> list[tuple[int, int]]:
    """(source, destination) starts of functions found exactly once in the destination,
    reduced to the longest run that increases in both."""
    index: dict[bytes, int] = {}
    seen_twice: set[bytes] = set()
    text = dst.text_end - dst.base
    for i in range(0, text - ANCHOR_BYTES + 1, 2):
        key = dst.code[i:i + ANCHOR_BYTES]
        if key in index:
            seen_twice.add(key)
        else:
            index[key] = i
    pairs = []
    for f in funcs:
        if f.size < ANCHOR_BYTES:
            continue
        key = src.code[f.addr - src.base:f.addr - src.base + ANCHOR_BYTES]
        if key in index and key not in seen_twice:
            pairs.append((f.addr, index[key] + dst.base))
    return longest_increasing(pairs)


def longest_increasing(pairs: list[tuple[int, int]]) -> list[tuple[int, int]]:
    """The longest run of (a, b) pairs that increases in both, sorted by a."""
    pairs = sorted(pairs)
    tails: list[int] = []
    tail_idx: list[int] = []
    prev = [-1] * len(pairs)
    for i, (_, b) in enumerate(pairs):
        j = bisect.bisect_left(tails, b)
        if j == len(tails):
            tails.append(b)
            tail_idx.append(i)
        else:
            tails[j] = b
            tail_idx[j] = i
        prev[i] = tail_idx[j - 1] if j else -1
    out = []
    i = tail_idx[-1] if tail_idx else -1
    while i != -1:
        out.append(pairs[i])
        i = prev[i]
    return out[::-1]


def _containing(funcs: list[Function], starts: list[int], addr: int) -> Function | None:
    i = bisect.bisect_right(starts, addr & ~1) - 1
    if i >= 0 and (addr & ~1) < funcs[i].addr + funcs[i].size:
        return funcs[i]
    return None


def match_functions(src: Image, dst: Image, funcs: list[Function],
                    anchors: list[tuple[int, int]] | None = None) -> tuple[dict[int, int], dict]:
    """{source function: destination address} and a report. `anchors`: (source, destination)
    function starts known some other way (tools/code_signatures.py), instead of the bytes'."""
    funcs = sorted(funcs, key=lambda f: f.addr)
    anchors = _anchors(src, dst, funcs) if anchors is None else longest_increasing(anchors)
    anchor_src = [a for a, _ in anchors]
    mapped: dict[int, int] = {}
    pairs: dict[int, list[tuple[int, int]]] = {}
    last_start, last_shift = dst.base, 0   # (listed functions can overlap: order by start)
    for f in funcs:
        j = bisect.bisect_right(anchor_src, f.addr)
        cands = [last_shift]
        for k in (j - 1, j, j - 2, j + 1):
            if 0 <= k < len(anchors):
                d = anchors[k][1] - anchors[k][0]
                if d not in cands:
                    cands.append(d)
        for d in cands:
            if f.addr + d < last_start:
                continue
            p = compare(src, dst, f.addr, f.addr + d, f.size, f.thumb)
            if p is not None:
                mapped[f.addr], pairs[f.addr] = f.addr + d, p
                last_start, last_shift = f.addr + d, d
                break
    # every branch and pointer that was set aside must land on its target's new address
    starts = [f.addr for f in funcs]
    inconsistent = 0
    while True:
        bad = set()
        for a, ps in pairs.items():
            for tu, te in ps:
                g = _containing(funcs, starts, tu)
                if g is not None and g.addr in mapped and mapped[g.addr] - g.addr != (te & ~1) - (tu & ~1):
                    bad.add(a)
        if not bad:
            break
        inconsistent += len(bad)
        for a in bad:
            del mapped[a], pairs[a]
    checked = sum(1 for ps in pairs.values() for tu, _ in ps
                  if (g := _containing(funcs, starts, tu)) is not None and g.addr in mapped)
    report = {"functions": len(funcs), "anchors": len(anchors), "mapped": len(mapped),
              "unmapped": [f for f in funcs if f.addr not in mapped],
              "cross_checked": checked, "dropped_inconsistent": inconsistent, "pairs": pairs}
    return mapped, report


def text_intervals(src: Image, dst: Image, funcs: list[Function], mapped: dict[int, int]) -> list[tuple[int, int, int]]:
    funcs = sorted(funcs, key=lambda f: f.addr)
    intervals: list[tuple[int, int, int]] = []
    cur: list[int] | None = None   # [start, end, shift]
    for f in funcs:
        if f.addr not in mapped:
            if cur:   # a changed function ends the interval
                intervals.append(tuple(cur))
                cur = None
            continue
        d = mapped[f.addr] - f.addr
        if cur and cur[2] == d and _gap_same(src, dst, cur[1], f.addr, d):
            cur[1] = max(cur[1], f.addr + f.size)
            continue
        if cur:
            intervals.append(tuple(cur))
        cur = [f.addr, f.addr + f.size, d]
    if cur:
        intervals.append(tuple(cur))
    return intervals


def _gap_same(src: Image, dst: Image, start: int, end: int, d: int) -> bool:
    """Code between two functions with the same shift: unlisted functions, literal pools."""
    if end <= start:
        return True
    return (compare(src, dst, start, start + d, end - start, False) is not None
            or compare(src, dst, start, start + d, end - start, True) is not None)


# ── the data ───────────────────────────────────────────────────────────────

def data_evidence(src: Image, dst: Image, funcs: list[Function], mapped: dict[int, int]) -> dict[int, collections.Counter]:
    """{source data address: Counter of its shifts}: every aligned word of a matched function that
    points into the data in both versions (literal pools: the addresses the code uses)."""
    found: dict[int, collections.Counter] = collections.defaultdict(collections.Counter)
    for f in funcs:
        if f.addr not in mapped:
            continue
        d = mapped[f.addr] - f.addr
        for a in range((f.addr + 3) & ~3, f.addr + f.size - 3, 4):
            wu, we = src.word(a), dst.word(a + d)
            if wu is not None and we is not None and src.in_data(wu) and dst.in_data(we) \
                    and abs(we - wu) < src.data_delta:
                found[wu][we - wu] += 1
    return found


def _split(src: Image, dst: Image, lo: int, hi: int, d1: int, d2: int) -> int | None:
    """Where in [lo, hi) the source data stops being at shift d1 and starts being at d2: the byte
    that agrees with the most bytes of both dumps (d1 before it, d2 from it on), or None when the
    bytes right around it don't say so (changed data, or no bytes)."""
    n = hi - lo
    if n <= 0:
        return None
    s0, a0, b0 = lo - src.base, lo + d1 - dst.base, lo + d2 - dst.base
    if s0 < 0 or a0 < 0 or b0 < 0 or s0 + n > len(src.code) or a0 + n > len(dst.code) or b0 + n > len(dst.code):
        return None
    s, d = src.code, dst.code
    m1 = [s[s0 + i] == d[a0 + i] for i in range(n)]
    m2 = [s[s0 + i] == d[b0 + i] for i in range(n)]
    best, best_k, before, after = -1, 0, 0, sum(m2)
    for k in range(n + 1):
        if before + after > best:
            best, best_k = before + after, k
        if k < n:
            before += m1[k]
            after -= m2[k]
    # the 8 bytes before the split must be at d1 and the 8 from it on at d2 (where there are such)
    if not all(m1[max(0, best_k - 8):best_k]) or not all(m2[best_k:best_k + 8]):
        return None
    return lo + best_k


def data_intervals(src: Image, dst: Image, evidence: dict[int, collections.Counter]) -> list[tuple[int, int, int]]:
    """Intervals [start, end) of the source data with one shift each, from the evidence: in each
    segment, runs of neighbouring addresses with the same shift, the first from the segment's start
    and the last to its end. A lone address whose shift differs from both its neighbours' (a number
    that looks like an address) is left out. Between two runs, where there are bytes, the boundary
    is where the bytes stop matching one shift and start matching the other; in .bss (or where the
    bytes don't tell) the addresses between the runs have no interval."""
    points = []
    for a, shifts in sorted(evidence.items()):
        d, n = shifts.most_common(1)[0]
        if n * 3 >= sum(shifts.values()) * 2:   # (a clear majority, else the address says nothing)
            points.append((a, d, sum(shifts.values())))
    out: list[tuple[int, int, int]] = []
    for seg_lo, seg_hi, bytes_hi in src.segments or ((src.data[0], src.data[1], src.initialized[1]),):
        runs: list[list[int]] = []   # [first, last, shift, weight]
        for a, d, n in points:
            if not seg_lo <= a < seg_hi:
                continue
            if runs and runs[-1][2] == d:
                runs[-1][1], runs[-1][3] = a, runs[-1][3] + n
            else:
                runs.append([a, a, d, n])
        # a lone, weakly held point between two runs of one other shift is noise
        changed = True
        while changed:
            changed = False
            for i in range(1, len(runs) - 1):
                if runs[i][0] == runs[i][1] and runs[i][3] <= 1 and runs[i - 1][2] == runs[i + 1][2] != runs[i][2]:
                    runs[i - 1][1], runs[i - 1][3] = runs[i + 1][1], runs[i - 1][3] + runs[i + 1][3]
                    del runs[i:i + 2]
                    changed = True
                    break
        start = seg_lo
        for i, (first, last, d, _) in enumerate(runs):
            if i + 1 == len(runs):
                out.append((start, seg_hi, d))
                break
            nfirst, nd = runs[i + 1][0], runs[i + 1][2]
            boundary = _split(src, dst, last + 1, min(nfirst, bytes_hi), d, nd) if last + 1 < bytes_hi else None
            if boundary is not None:
                out.append((start, boundary, d))
                start = boundary
            else:
                out.append((start, last + 4, d))   # (the address the code points to and the word after it)
                start = nfirst
    return [(s, e, d) for s, e, d in out if e > s]


def build_shifts(src: Image, dst: Image, funcs: list[Function],
                 anchors: list[tuple[int, int]] | None = None) -> tuple[Shifts, dict]:
    mapped, report = match_functions(src, dst, funcs, anchors)
    data, dints = None, []
    if src.data != (0, 0):
        evidence = data_evidence(src, dst, funcs, mapped)
        dints = data_intervals(src, dst, evidence)
        moved = any(d != 0 for _, _, d in dints) or sum(e - s for s, e, _ in dints) < sum(
            e - s for s, e, _ in (src.segments or ((src.data[0], src.data[1], 0),)))
        if moved:
            data = src.data
            # a matched function whose data pointers land somewhere else is not the same function
            probe = Shifts([], None, None, dints, src.data)
            dropped = 0
            for a, ps in list(report["pairs"].items()):
                if any(src.in_data(tu) and probe.translate(tu) != te for tu, te in ps):
                    del mapped[a]
                    dropped += 1
            report["dropped_data"] = dropped
            report["mapped"] = len(mapped)
            report["unmapped"] = [f for f in funcs if f.addr not in mapped]
        report["data_points"] = len(evidence)
        report["data_intervals"] = len(dints) if moved else 0
    intervals = text_intervals(src, dst, funcs, mapped)
    report["intervals"] = len(intervals)
    return Shifts(intervals, (src.base, src.text_end), None, dints if data else None, data), report


def load_image(exheader_path: str, code_path: str) -> tuple[Image, exh.ExHeader, bytes]:
    with open(exheader_path, "rb") as f:
        header = exh.parse(f.read())
    with open(code_path, "rb") as f:
        code = codebin2elf.load_code(header, f.read())
    return image_of(header, code), header, code


def image_of(header: exh.ExHeader, code: bytes) -> Image:
    ro_end, data_end = header.ro.address + header.ro.size, header.data.address + header.data.size
    return Image(header.text.address, code, header.text.address + header.text.size,
                 (header.ro.address, data_end + header.bss_size), (header.ro.address, data_end),
                 ((header.ro.address, ro_end, ro_end), (header.data.address, data_end + header.bss_size, data_end)))


# ── MHXX and MH Generations: the .cro modules, and function starts known another way ────────────

MODULE_DATA_DELTA = 0x01000000   # a module's words point into the code.bin and its own read-only data, both of
                                 # which move between two versions (a slot by a whole module's size)


@dataclass(frozen=True)
class ModuleImage(Image):
    """A module relocated at its slot (tools/cro.py). Its words that point into the code.bin or into
    itself may differ between the two versions (each word's own value, checked as a pair); the words
    ldr:ro writes only at run time (into its .data or .bss) are zero in both."""
    ranges: tuple[tuple[int, int], ...] = ()

    def in_data(self, addr: int) -> bool:
        return any(s <= addr < e for s, e in self.ranges)


def module_image(m, code_range: tuple[int, int]) -> ModuleImage:
    image = bytearray(m.image)
    for a in m.nofold:
        o = a - m.image_base
        if 0 <= o <= len(image) - 4:
            image[o:o + 4] = bytes(4)
    return ModuleImage(m.image_base, bytes(image), m.text[1], data_delta=MODULE_DATA_DELTA,
                       ranges=(code_range, (m.image_base, m.image_base + len(image))))


def module_functions(m) -> list[Function]:
    """A module's functions: its exports and the code its relocations point to, and the targets of its
    calls (ARM BL and BLX), each up to the next."""
    t0, t1 = m.text
    starts: dict[int, bool] = {}
    for a, mode in list(m.pointers.items()) + list(m.exports.items()):
        if t0 <= (a & ~1) < t1:
            starts.setdefault(a & ~1, mode == "thumb" or bool(a & 1))
    o0 = (t0 - m.image_base + 3) & ~3
    words = struct.unpack_from(f"<{(t1 - m.image_base - o0) // 4}I", m.image, o0)
    for i, w in enumerate(words):
        at = m.image_base + o0 + 4 * i
        off = ((w & 0xFFFFFF) ^ 0x800000) - 0x800000
        if w >> 24 == 0xEB:                      # bl
            t, thumb = at + 8 + 4 * off, False
        elif w >> 25 == 0x7D:                    # blx #imm (to Thumb)
            t, thumb = at + 8 + 4 * off + ((w >> 23) & 2), True
        else:
            continue
        if t0 <= t < t1:
            starts.setdefault(t, thumb)
    order = sorted(starts)
    return [Function(a, (order[i + 1] if i + 1 < len(order) else t1) - a, starts[a]) for i, a in enumerate(order)]


def module_shifts(src_mods: list, dst_mods: list, src_code: tuple[int, int], dst_code: tuple[int, int]
                  ) -> tuple[list[tuple[int, int, int]], dict]:
    """The modules' intervals (module by module, by name) and a report: functions, mapped, their pairs."""
    dst_by = {m.cro.name: m for m in dst_mods}
    intervals, pairs, starts = [], {}, set()
    mapped_n = 0
    for m in sorted(src_mods, key=lambda m: m.slot):
        funcs = module_functions(m)
        starts.update(f.addr for f in funcs)
        other = dst_by.get(m.cro.name)
        if other is None:
            continue
        src, dst = module_image(m, src_code), module_image(other, dst_code)
        mapped, report = match_functions(src, dst, funcs)
        mapped_n += len(mapped)
        intervals += text_intervals(src, dst, funcs, mapped)
        pairs.update({a: ps for a, ps in report["pairs"].items() if a in mapped})
    return intervals, {"functions": len(starts), "mapped": mapped_n, "pairs": pairs, "starts": starts}


def call_entries(shifts: Shifts, pairs: dict[int, list[tuple[int, int]]], starts: set[int]) -> dict[int, int]:
    """Function starts that no interval maps, from the calls and code pointers of the functions that
    are mapped: where every such call lands in the other version (one place)."""
    seen: dict[int, set[int]] = collections.defaultdict(set)
    for a, ps in pairs.items():
        if shifts._code(a & ~1) is None:
            continue
        for tu, te in ps:
            u = tu & ~1
            if u in starts and shifts._code(u) is None and (tu & 1) == (te & 1):
                seen[u].add(te)
    return {u: next(iter(ts)) for u, ts in seen.items() if len(ts) == 1}


def vtable_entries(shifts: Shifts, src_table: str, dst_table: str) -> tuple[dict[int, int], dict]:
    """Function starts from tools/mt_vtables.py's tables of both versions: a class's slot in one is
    the same class's slot in the other, for the classes whose slot count is the same in both and
    whose vtable is the only table with their getDTI (not a module's copy of an inline class, which
    one version may have taken from one module and the other from another). Where the code's map
    says otherwise (a lookalike: the same bytes but for the vtable a destructor stores) the vtable's
    place is returned too, and counted."""
    import mt_vtables
    src, dst = mt_vtables.Table(src_table), mt_vtables.Table(dst_table)
    seen: dict[int, set[int]] = collections.defaultdict(set)
    agree = disagree = 0
    for name in src.rows:
        if src.rows[name]["tables"] != "1" or dst.rows.get(name, {}).get("tables") != "1":
            continue
        a, b = src.entries(name), dst.entries(name)
        if not a or len(a) != len(b):
            continue
        for x, y in zip(a, b):
            if x and y and (x & 1) == (y & 1):
                seen[x & ~1].add(y)
    out = {}
    for u, ts in seen.items():
        if len(ts) != 1:
            continue
        t = next(iter(ts))
        known = shifts._code(u)
        if known is not None and known == t & ~1:
            agree += 1
            continue
        disagree += known is not None
        out[u] = t
    return out, {"agree": agree, "disagree": disagree}


def carry_tables(shifts: Shifts, src_dir: str, dst_dir: str, files: list[str], partial: bool = False,
                 name: str = "the other version") -> list[str]:
    """hooks.txt and tunables.txt of one version's folder written for another's: every address moved
    with the map, the rest of each line and the comments as they are. A tunable needs the same code
    around it; a hook point at a function start known only by its calls or its vtable slot moves with
    a warning (its handler reads that version's code and objects). Returns the warnings; an address
    with no place stops it, unless `partial` (then its line is left out, as a comment)."""
    warnings, missing = [], []
    out: dict[str, str] = {}
    for fname in files:
        with open(os.path.join(src_dir, fname), encoding="utf-8") as f:
            lines = f.read().splitlines()
        res = []
        for line in lines:
            parts = line.split(None, 1)
            if not parts or line.startswith("#"):
                res.append(line)
                continue
            a = int(parts[0], 16)
            t, how = shifts.translate(a), shifts.how(a)
            # (a tunable, and an instruction hook point (a hook's name with `@`, tools/recompile.py), needs the same
            # code around it: its handler reads that instruction's registers)
            insn = fname == "hooks.txt" and len(parts) > 1 and parts[1].startswith("@")
            if (fname == "tunables.txt" or insn) and how != "code":
                t = None
            if t is None:
                missing.append(f"{fname}: {line}")
                res.append(f"# (no address in {name}) {line}")
                continue
            if how not in (None, "code"):
                warnings.append(f"{fname}: 0x{a:08x} -> 0x{t:08x} by its {how} only, the code differs: check the "
                                f"handler against {name}'s ({line.split('#')[0].strip()})")
            width = len(parts[0])
            res.append(f"0x{t:0{width - 2}x}" + line[width:])
        out[fname] = "\n".join(res) + "\n"
    if missing and not partial:
        raise SystemExit("no address in " + name + " for:\n  " + "\n  ".join(missing))
    for fname, text in out.items():
        with open(os.path.join(dst_dir, fname), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    return warnings + [f"left out: {m}" for m in missing]


def same_layout(a: exh.ExHeader, b: exh.ExHeader) -> list[str]:
    """What, besides .text's size, differs between the two layouts (empty when their data is laid out alike)."""
    out = []
    for name in ("ro", "data"):
        sa, sb = getattr(a, name), getattr(b, name)
        if (sa.address, sa.size) != (sb.address, sb.size):
            out.append(f".{name}: 0x{sa.address:08x}+0x{sa.size:x} vs 0x{sb.address:08x}+0x{sb.size:x}")
    if a.text.address != b.text.address:
        out.append(f".text base: 0x{a.text.address:08x} vs 0x{b.text.address:08x}")
    if a.bss_size != b.bss_size:
        out.append(f".bss size: 0x{a.bss_size:x} vs 0x{b.bss_size:x}")
    return out


def load_functions(path: str) -> list[Function]:
    return [Function(int(r["address"], 16), int(r["size"], 16), r["mode"] == "thumb")
            for r in bft.read_tsv(path)]


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build", help="map the source version's functions into the destination's code")
    b.add_argument("--src-exheader", required=True)
    b.add_argument("--src-code", required=True)
    b.add_argument("--dst-exheader", required=True)
    b.add_argument("--dst-code", required=True)
    b.add_argument("--functions", default=os.path.join(os.path.dirname(__file__), "..", "config", "functions.tsv"))
    b.add_argument("--src-name", default="USA v1.3.0")
    b.add_argument("--name", required=True, help="the destination version, for the file's header")
    b.add_argument("-o", "--out", required=True)
    # (MHXX, MH Generations) the .cro modules, read from the dumps (tools/cro.py), and the classes' vtables
    b.add_argument("--src-romfs", nargs="*", default=[], help="the source's dumps with its modules (update first)")
    b.add_argument("--dst-romfs", nargs="*", default=[], help="the destination's")
    b.add_argument("--src-modules", help="the modules' folder in the source's RomFS (/modules_MasterRelease)")
    b.add_argument("--dst-modules", help="the destination's (default: the source's)")
    b.add_argument("--src-vtables", help="the source's mt_vtables.tsv (tools/mt_vtables.py)")
    b.add_argument("--dst-vtables", help="the destination's")
    b.add_argument("--data-delta", type=lambda s: int(s, 0), default=MAX_DATA_DELTA,
                   help="how far a data pointer may have moved (Generations from MHXX: 0x100000)")
    t = sub.add_parser("translate", help="print the destination address of source addresses")
    t.add_argument("shifts")
    t.add_argument("addresses", nargs="+")
    c = sub.add_parser("tables", help="write a version's hooks.txt and tunables.txt for another version")
    c.add_argument("shifts")
    c.add_argument("src_dir", help="the source version's tables (config/xx)")
    c.add_argument("dst_dir", help="the destination's (config/xx10)")
    c.add_argument("--files", nargs="+", default=["hooks.txt", "tunables.txt"])
    c.add_argument("--partial", action="store_true", help="leave out (as comments) what has no address there")
    args = ap.parse_args(argv)

    if args.cmd == "translate":
        shifts = Shifts.load(args.shifts)
        for a in args.addresses:
            r = shifts.translate(int(a, 16))
            how = shifts.how(int(a, 16))
            print(f"0x{int(a, 16):08x} -> " + ("unmapped" if r is None else f"0x{r:08x}")
                  + (f" ({how} only)" if how not in (None, "code") else ""))
        return 0
    if args.cmd == "tables":
        shifts = Shifts.load(args.shifts)
        name = os.path.basename(os.path.normpath(args.dst_dir))
        for w in carry_tables(shifts, args.src_dir, args.dst_dir, args.files, args.partial, name):
            print(f"warning: {w}")
        print(f"wrote {', '.join(os.path.join(args.dst_dir, f) for f in args.files)}")
        return 0

    src, src_h, src_code = load_image(args.src_exheader, args.src_code)
    dst, dst_h, dst_code = load_image(args.dst_exheader, args.dst_code)
    src = replace(src, data_delta=args.data_delta)
    problems = same_layout(src_h, dst_h)
    if problems:
        print("the two versions' data differ (" + "; ".join(problems) + "): the map gets a data section")
    funcs = load_functions(args.functions)
    shifts, report = build_shifts(src, dst, funcs)
    extra = []
    starts = {f.addr for f in funcs}
    pairs = {a: ps for a, ps in report["pairs"].items()}
    if args.src_modules and args.src_romfs and args.dst_romfs:
        import cro
        quiet = lambda m: None  # noqa: E731
        src_m = cro.game_modules(args.src_romfs, args.src_modules.strip("/"), log=quiet).modules
        dst_m = cro.game_modules(args.dst_romfs, (args.dst_modules or args.src_modules).strip("/"), log=quiet).modules
        mints, mrep = module_shifts(src_m, dst_m, (src.base, src.data[1] or src.text_end),
                                    (dst.base, dst.data[1] or dst.text_end))
        shifts.modules = (min(m.image_base for m in src_m), max(m.image_base + len(m.image) for m in src_m))
        shifts.module_intervals, shifts.module_starts = sorted(mints), [s for s, _, _ in sorted(mints)]
        starts |= mrep["starts"]
        pairs.update(mrep["pairs"])
        extra.append(f"modules: {mrep['mapped']}/{mrep['functions']} functions mapped "
                     f"({len(src_m)} in the source, {len(set(m.cro.name for m in src_m) & set(m.cro.name for m in dst_m))}"
                     f" in both), {len(mints)} intervals")
    calls = call_entries(shifts, pairs, starts)
    shifts.entries.update({u: (t, "calls") for u, t in calls.items()})
    if args.src_vtables and args.dst_vtables:
        vt, vrep = vtable_entries(shifts, args.src_vtables, args.dst_vtables)
        clash = [u for u in vt if u in calls and calls[u] != vt[u]]
        for u in clash:
            del shifts.entries[u]
        shifts.entries.update({u: (t, "vtable") for u, t in vt.items() if u not in calls})
        extra.append(f"vtables: {vrep['agree']} functions where the code's map agrees, {vrep['disagree']} where it put "
                     f"a lookalike (the vtable's place kept); {sum(1 for u in vt if u not in calls)} function starts "
                     f"in all, {len(clash)} dropped as the calls say otherwise")
    if calls:
        extra.insert(0, f"calls: {len(calls)} function starts whose code differs, from the calls of the mapped ones")
    shifts.header = [
        f"Shifts from {args.src_name} (code sha1 {hashlib.sha1(src_code).hexdigest()}) "
        f"to {args.name} (code sha1 {hashlib.sha1(dst_code).hexdigest()}).",
        "Built by tools/version_map.py from both dumps; addresses only. Each line: <start> <end> <shift>:",
        "source addresses in [start, end) are at address + shift. The text section covers .text;" + (
            " the data section .rodata to the end of .bss (an address there in no interval has no translation)."
            if shifts.data else " outside .text, addresses are the same."),
        f"{report['mapped']}/{report['functions']} listed functions mapped, "
        f"{report['cross_checked']} branches and code pointers cross-checked"
        + (f", {report['data_points']} data addresses used by the code compared." if shifts.data else "."),
    ] + ([f"{e}." for e in extra] if extra else [])
    if shifts.modules or shifts.entries:
        shifts.header.append("The modules section: the .cro modules' code at their slots (tools/cro.py), the same way. "
                             "The entries section: <source> <destination> <how>, a function start only (calls, vtable).")
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8", newline="\n") as f:
        f.write(shifts.dumps())
    print(f"{report['mapped']}/{report['functions']} functions mapped ({report['anchors']} anchors), "
          f"{report['intervals']} intervals; {report['cross_checked']} branches/pointers cross-checked, "
          f"{report['dropped_inconsistent']} functions dropped as inconsistent"
          + (f"; data: {report['data_points']} addresses, {report['data_intervals']} intervals, "
             f"{report.get('dropped_data', 0)} functions dropped for their data pointers" if shifts.data else ""))
    for e in extra:
        print(e)
    if not args.src_modules:   # (MHXX's lists would be tens of thousands of lines)
        for f in report["unmapped"]:
            print(f"  unmapped: 0x{f.addr:08x} size 0x{f.size:x} {'thumb' if f.thumb else 'arm'}")
    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
