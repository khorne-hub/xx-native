#!/usr/bin/env python3
"""The vtable of every MT Framework class, from the class registry (config/<folder>/mt_classes.tsv, tools/mt_dti.py).

Every MT class has a two-instruction getDTI virtual, `ldr r0, =<its DTI>; bx lr` (ARM or Thumb), in vtable slot 5
(MtObject's: slots 0-1 the destructors, 4 createProperty, 5 getDTI). So a class's vtable is the table of the read-only
data that holds its getDTI, less 0x14. In MHXX and MH Generations many classes live in the .cro modules (roVillage's
menus, roTitle's, the monsters'): their getDTI and vtable are in the module, at its slot (tools/cro.py), which is where
the code library has the module's code, so a vtable entry there is a hook point's address as it is.

A class that declares no DTI of its own (a template, a helper) reuses its base's getDTI, so a getDTI can be in more
tables than its class's: the class's is the one most code loads (its constructor and destructor store it in the
object), and the row says how many tables there were. A class found in a module and in the code.bin (a module's own
copy of an inline class) is the code.bin's.

The table (config/<folder>/mt_vtables.tsv) holds addresses only, no game data: name, DTI, vtable, where it is (code or
the module's name), its slot count, the tables that held its getDTI, the code that loads it (literal words; the first
function that does, from functions.tsv for the code.bin), and the slots whose function differs from the parent's same
slot (`slot=address`): with the parents' rows that is the whole vtable, so the other commands need no dump. The slot
count is where the next table or a word that is no code pointer starts: the last slots of a class whose vtable is
followed by a non-MT class's may be that one's.

usage: mt_vtables.py build --version xx_jpn_v140 --exheader game/exheader.bin --code game/code.bin \\
           --romfs "<update dump>" "<base game dump>"        (writes config/xx/mt_vtables.tsv)
       mt_vtables.py build --classes other/mt_classes.tsv --exheader ... --code ... -o other.tsv   (no modules: MH4U)
       mt_vtables.py slot uFreeCamera 19 [--table config/xx/mt_vtables.tsv ...]
       mt_vtables.py find 0x20bc55a0 [--table ...]           (the classes and slots that hold a function)
       mt_vtables.py like --from mh4u_vtables.tsv 0x002535f8 [--table ...]   (the same class and slot here)
Everything this reads is the player's own game: only addresses are written.
"""
from __future__ import annotations

import argparse
import array
import bisect
import collections
import json
import os
import struct
import sys
from dataclasses import dataclass, field

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import build_function_table as bft  # noqa: E402
import exheader as exh  # noqa: E402

GETDTI_SLOT = 5
TABLES = ["config/xx/mt_vtables.tsv", "config/xx10/mt_vtables.tsv", "config/gen/mt_vtables.tsv"]
COLUMNS = ["name", "dti", "vtable", "where", "slots", "tables", "refs", "loaded_by", "parent", "overrides"]


@dataclass
class Space:
    """A piece of the address space with bytes: the code.bin, or a module relocated at its slot."""
    name: str            # "code" or the module's name
    base: int
    data: bytes
    text: tuple          # [start, end) of its code
    entries: list = field(default_factory=list)   # (modules) its known code addresses, sorted: functions' starts

    def u32(self, a: int) -> int | None:
        o = a - self.base
        return struct.unpack_from("<I", self.data, o)[0] if 0 <= o <= len(self.data) - 4 else None


class Memory:
    def __init__(self, spaces: list[Space]):
        self.spaces = sorted(spaces, key=lambda s: s.base)
        self.starts = [s.base for s in self.spaces]
        self.texts = sorted((s.text[0], s.text[1]) for s in self.spaces)
        self.text_starts = [t[0] for t in self.texts]

    def space(self, a: int) -> Space | None:
        i = bisect.bisect_right(self.starts, a) - 1
        if i >= 0 and a < self.spaces[i].base + len(self.spaces[i].data):
            return self.spaces[i]
        return None

    def u32(self, a: int) -> int | None:
        s = self.space(a)
        return s.u32(a) if s else None

    def is_code(self, w: int) -> bool:
        a = w & ~1
        i = bisect.bisect_right(self.text_starts, a) - 1
        return i >= 0 and a < self.texts[i][1]


def getdti_functions(space: Space, dtis: set[int]) -> dict[int, int]:
    """{getDTI function (Thumb bit set for Thumb): DTI} in a space's code."""
    found = {}
    t0, t1 = space.text
    o0 = t0 - space.base
    words = array.array("I", space.data[o0 & ~3:(t1 - space.base) & ~3])
    wbase = space.base + (o0 & ~3)
    for i in range(len(words) - 1):
        w0 = words[i]
        if (w0 & 0xFFFFF000) == 0xE59F0000 and words[i + 1] == 0xE12FFF1E:   # ldr r0, [pc, #n]; bx lr
            a = wbase + 4 * i
            lit = space.u32(a + 8 + (w0 & 0xFFF))
            if lit in dtis:
                found[a] = lit
    halves = array.array("H", space.data[o0 & ~1:(t1 - space.base) & ~1])
    hbase = space.base + (o0 & ~1)
    for i in range(len(halves) - 1):
        h0 = halves[i]
        if (h0 & 0xFF00) == 0x4800 and halves[i + 1] == 0x4770:              # ldr r0, [pc, #n]; bx lr
            a = hbase + 2 * i
            lit = space.u32(((a + 4) & ~3) + (h0 & 0xFF) * 4)
            if lit in dtis:
                found[a | 1] = lit
    return found


def word_hits(space: Space, values, start: int, end: int) -> list[tuple[int, int]]:
    """(address, value) of the aligned words in [start, end) of a space whose value is in `values`."""
    start, end = max(start, space.base), min(end, space.base + len(space.data))
    o = (start - space.base + 3) & ~3
    words = array.array("I", space.data[o:(end - space.base) & ~3])
    base = space.base + o
    return [(base + 4 * i, w) for i, w in enumerate(words) if w in values]


@dataclass
class VTable:
    name: str
    dti: int
    parent: str
    vtable: int = 0
    where: str = ""
    entries: list = field(default_factory=list)
    tables: int = 0
    refs: int = 0
    loaded_by: int = 0


def scan(memory: Memory, classes: list[dict], functions: list[int] | None = None) -> list[VTable]:
    """Every class's vtable (0 when no table holds its getDTI)."""
    dtis = {int(r["dti"], 16): r for r in classes}
    getdti: dict[int, int] = {}
    for sp in memory.spaces:
        getdti.update(getdti_functions(sp, set(dtis)))
    # the tables that hold a getDTI (in a module's read-only data, or the code.bin's .rodata and .data)
    cands: dict[int, list[tuple[int, Space]]] = collections.defaultdict(list)
    for sp in memory.spaces:
        for a, w in word_hits(sp, getdti, sp.text[1], sp.base + len(sp.data)):
            cands[getdti[w]].append((a - 4 * GETDTI_SLOT, sp))
    starts = {v for vs in cands.values() for v, _ in vs}
    # the code that loads each table (literal words in the code)
    loads: dict[int, list[int]] = collections.defaultdict(list)
    for sp in memory.spaces:
        for a, w in word_hits(sp, starts, sp.text[0], sp.text[1]):
            loads[w].append(a)
    ordered = sorted(starts)

    def entries(v: int, sp: Space) -> list[int]:
        i = bisect.bisect_right(ordered, v)
        stop = ordered[i] - 8 if i < len(ordered) else sp.base + len(sp.data)
        out = []
        a = v
        while a < stop:
            w = sp.u32(a)
            if w is None or (w != 0 and not memory.is_code(w)):
                break
            out.append(w)
            a += 4
        while out and out[-1] == 0:
            out.pop()
        return out

    def first_function(literal: int) -> int:
        sp = memory.space(literal)
        starts_ = sp.entries if sp and sp.name != "code" else functions
        if not starts_:
            return 0
        i = bisect.bisect_right(starts_, literal) - 1
        return starts_[i] if i >= 0 else 0

    out = []
    for d, r in dtis.items():
        vt = VTable(r["name"], d, r.get("parent_name") or "")
        cs = cands.get(d, [])
        if cs:
            # the code.bin's before a module's copy, then the table most code loads, then the first
            best = max(cs, key=lambda c: (c[1].name == "code", len(loads.get(c[0], ())), -c[0]))
            vt.vtable, vt.where = best[0], best[1].name
            vt.entries = entries(*best)
            vt.tables = len(cs)
            vt.refs = len(loads.get(best[0], ()))
            if vt.refs:
                vt.loaded_by = first_function(min(loads[best[0]]))
        out.append(vt)
    return out


def overrides(vt: VTable, by_name: dict[str, VTable]) -> list[tuple[int, int]]:
    parent = by_name.get(vt.parent)
    pe = parent.entries if parent and parent.vtable else []
    return [(i, e) for i, e in enumerate(vt.entries) if i >= len(pe) or pe[i] != e]


def write_tsv(vts: list[VTable], path: str, header: str) -> None:
    by_name = {v.name: v for v in vts}
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(f"# {header}\n")
        f.write("# Built by tools/mt_vtables.py: addresses only. overrides: the slots whose function is not the parent's"
                " (slot=address); with the parents' rows, the whole vtable.\n")
        f.write("\t".join(COLUMNS) + "\n")
        for v in sorted(vts, key=lambda v: (v.vtable == 0, v.vtable, v.name)):
            ov = " ".join(f"{i}={e:x}" for i, e in overrides(v, by_name)) if v.vtable else ""
            f.write("\t".join([v.name, f"0x{v.dti:08x}", f"0x{v.vtable:08x}" if v.vtable else "", v.where,
                               str(len(v.entries)), str(v.tables), str(v.refs),
                               f"0x{v.loaded_by:08x}" if v.loaded_by else "", v.parent, ov]) + "\n")


class Table:
    """A written mt_vtables.tsv: each class's whole vtable, rebuilt from its own row and its parents'."""

    def __init__(self, path: str):
        self.path = os.path.relpath(path, ROOT).replace(os.sep, "/") if os.path.abspath(path).startswith(ROOT) else path
        self.rows = {r["name"]: r for r in bft.read_tsv(path)}
        self._full: dict[str, list[int]] = {}

    def entries(self, name: str) -> list[int]:
        if name in self._full:
            return self._full[name]
        r = self.rows.get(name)
        if not r or not r["vtable"]:
            return []
        parent = self.entries(r["parent"]) if r["parent"] in self.rows and r["parent"] != name else []
        n = int(r["slots"])
        e = (parent + [0] * n)[:n]
        for item in r["overrides"].split():
            i, a = item.split("=")
            if int(i) < n:
                e[int(i)] = int(a, 16)
        self._full[name] = e
        return e

    def slot(self, name: str, i: int) -> int | None:
        e = self.entries(name)
        return e[i] if 0 <= i < len(e) else None

    def find(self, addr: int) -> list[tuple[str, int]]:
        """(class, slot) of every vtable that holds `addr` (with or without the Thumb bit)."""
        out = []
        for name in self.rows:
            for i, e in enumerate(self.entries(name)):
                if e and (e & ~1) == (addr & ~1):
                    out.append((name, i))
        return out


def load_memory(exheader_path: str, code_path: str, images: list[str], folder: str | None) -> Memory:
    with open(exheader_path, "rb") as f:
        h = exh.parse(f.read())
    with open(code_path, "rb") as f:
        code = f.read()
    spaces = [Space("code", h.text.address, code, (h.text.address, h.text.address + h.text.size))]
    if folder and images:
        import cro
        gm = cro.game_modules(images, folder.strip("/"), log=lambda m: print(m, file=sys.stderr))
        for m in gm.modules:
            spaces.append(Space(m.cro.name, m.image_base, bytes(m.image), m.text,
                                sorted({a & ~1 for a in list(m.pointers) + list(m.exports)})))
    return Memory(spaces)


def version_entry(key: str) -> dict:
    with open(os.path.join(ROOT, "config", "versions.json"), encoding="utf-8") as f:
        data = json.load(f)
    for v in data if isinstance(data, list) else data.get("versions", []):
        if v.get("key") == key:
            return v
    raise SystemExit(f"{key}: not in config/versions.json")


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("--version", help="a key of config/versions.json: its tables' folder and modules")
    b.add_argument("--exheader", required=True)
    b.add_argument("--code", required=True, help="the decompressed code.bin")
    b.add_argument("--romfs", nargs="*", default=[], help="the dumps the modules are read from (update first)")
    b.add_argument("--classes", help="mt_classes.tsv (default: the version's)")
    b.add_argument("--functions", help="functions.tsv (default: the version's)")
    b.add_argument("-o", "--out", help="default: the version's folder, mt_vtables.tsv")
    for name in ("slot", "find", "like"):
        p = sub.add_parser(name)
        p.add_argument("--table", nargs="*", default=None, help=f"default: {' '.join(TABLES)}")
        if name == "slot":
            p.add_argument("cls")
            p.add_argument("index", type=lambda s: int(s, 0))
        else:
            p.add_argument("addresses", nargs="+", type=lambda s: int(s, 0))
        if name == "like":
            p.add_argument("--from", dest="src", required=True, help="the other game's (or version's) table")
    args = ap.parse_args(argv)

    if args.cmd == "build":
        version = version_entry(args.version) if args.version else {}
        folder = os.path.join(ROOT, version["config"]) if version else None
        classes = args.classes or (folder and os.path.join(folder, "mt_classes.tsv"))
        functions = args.functions or (folder and os.path.join(folder, "functions.tsv"))
        out = args.out or (folder and os.path.join(folder, "mt_vtables.tsv"))
        if not classes or not out:
            raise SystemExit("give --version, or --classes and -o")
        memory = load_memory(args.exheader, args.code, args.romfs, version.get("modules"))
        starts = sorted(int(r["address"], 16) for r in bft.read_tsv(functions)) if functions and \
            os.path.exists(functions) else None
        vts = scan(memory, bft.read_tsv(classes), starts)
        found = [v for v in vts if v.vtable]
        in_modules = sum(1 for v in found if v.where != "code")
        header = (f"{version.get('name', os.path.basename(args.code))}: {len(found)} of {len(vts)} classes' vtables, "
                  f"{in_modules} in the modules")
        write_tsv(vts, out, header)
        print(f"{header}; {sum(1 for v in found if v.tables > 1)} chosen among several tables; wrote {out}")
        missing = sorted(v.name for v in vts if not v.vtable)
        if missing:
            print(f"no table holds the getDTI of: {', '.join(missing)}")
        return 0

    tables = [Table(os.path.join(ROOT, t) if not os.path.isabs(t) else t) for t in (args.table or TABLES)
              if os.path.exists(os.path.join(ROOT, t) if not os.path.isabs(t) else t)]
    if args.cmd == "slot":
        for t in tables:
            a = t.slot(args.cls, args.index)
            print(f"{t.path}: {args.cls} slot {args.index} = " + (f"0x{a:08x}" if a is not None else "-"))
    elif args.cmd == "find":
        for a in args.addresses:
            for t in tables:
                hits = t.find(a)
                print(f"0x{a:08x} {t.path}: " + (", ".join(f"{c} {i}" for c, i in hits[:12]) or "-")
                      + (f" (+{len(hits) - 12})" if len(hits) > 12 else ""))
    else:
        # (between versions of one game the slots are the same; between two games the engine may have gained a virtual
        # (MH4U's uCamera has 20 slots, MHXX's 21, and getProjMatrix went from 19 to 20): a class whose slot count
        # differs is flagged, and the function's bytes have the last word)
        src = Table(args.src)
        for a in args.addresses:
            hits = src.find(a)
            print(f"0x{a:08x}: " + (", ".join(f"{c} {i}" for c, i in hits[:6]) or "in no vtable of the other table"))
            for t in tables:
                seen = []
                for c, i in hits:
                    here = t.slot(c, i)
                    if here is not None:
                        n, m = len(t.entries(c)), len(src.entries(c))
                        seen.append(f"{c} {i} = 0x{here:08x}" + (f" ({n} slots here, {m} there: check {i + n - m})"
                                                                 if n != m else ""))
                print(f"  {t.path}: " + ("; ".join(seen[:6]) or "-"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
