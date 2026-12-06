#!/usr/bin/env python3
"""The game's .cro modules (MHXX, MH Generations): read them, give each one a fixed address of its own (its slot) and
relocate it there, so that tools/recompile.py translates its code like the code.bin's.

The game loads its modules at run time with the console's ldr:ro service, at an address it picks (cro_address), which
changes with the modules loaded before (a quest's weapon and monsters). The native runtime's ldr:ro (native/src/services
/ldr) rebases each module at its slot instead, the same way as here (Azahar's CROHelper, src/core/hle/service/ldr_ro),
and copies it there and to cro_address, where the game reads its header. So every word of the module's code and
read-only data that ldr:ro writes is known here, except:
  - words that point into the module's .data or .bss: those segments live in buffers the game gives (LoadCRO's
    data_segment_address, bss_segment_address);
  - named imports (resolved by name from whatever module is loaded).
Those are `nofold`: the recompiled code reads them at run time. Imports from |static| (the code.bin) are known: the
static module never moves.

The code.bin itself has import slots that ldr:ro fills with a module's exports when the module is loaded (static.crs's
external relocations): `static_import_targets` lists them, and the code.bin is recompiled without folding them.

Only R_ARM_ABS32 (type 2) relocations are known in these games (all of MHXX 1.4's 136k); another type stops the tool.

usage: cro.py <update dump> <base dump>... --modules modules_MasterRelease   (prints the modules and their slots)
Everything this reads is the player's own game: nothing it makes leaves the build directory.
"""
from __future__ import annotations

import argparse
import os
import struct
import sys
import zlib
from dataclasses import dataclass, field

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

HEADER_SIZE = 0x138
SLOT_BASE = 0x20000000          # nothing of the console's address space is there (the native runtime's ldr:ro too)
SLOT_ALIGN = 0x10000
ABS32 = 2
SEG_TEXT, SEG_RODATA, SEG_DATA, SEG_BSS = 0, 1, 2, 3

# u32 header fields from 0x80 (Azahar's CROHelper::HeaderField)
FIELDS = ["Magic", "NameOffset", "NextCRO", "PreviousCRO", "FileSize", "BssSize", "FixedSize", "UnknownZero",
          "UnkSegmentTag", "OnLoadSegmentTag", "OnExitSegmentTag", "OnUnresolvedSegmentTag", "CodeOffset", "CodeSize",
          "DataOffset", "DataSize", "ModuleNameOffset", "ModuleNameSize", "SegmentTableOffset", "SegmentNum",
          "ExportNamedSymbolTableOffset", "ExportNamedSymbolNum", "ExportIndexedSymbolTableOffset",
          "ExportIndexedSymbolNum", "ExportStringsOffset", "ExportStringsSize", "ExportTreeTableOffset", "ExportTreeNum",
          "ImportModuleTableOffset", "ImportModuleNum", "ExternalRelocationTableOffset", "ExternalRelocationNum",
          "ImportNamedSymbolTableOffset", "ImportNamedSymbolNum", "ImportIndexedSymbolTableOffset",
          "ImportIndexedSymbolNum", "ImportAnonymousSymbolTableOffset", "ImportAnonymousSymbolNum",
          "ImportStringsOffset", "ImportStringsSize", "StaticAnonymousSymbolTableOffset", "StaticAnonymousSymbolNum",
          "InternalRelocationTableOffset", "InternalRelocationNum", "StaticRelocationTableOffset",
          "StaticRelocationNum"]


class CroError(ValueError):
    pass


def _u32(b: bytes, o: int) -> int:
    return struct.unpack_from("<I", b, o)[0]


def _cstr(b: bytes, o: int) -> str:
    e = b.index(b"\0", o)
    return b[o:e].decode("ascii", "replace")


@dataclass
class Segment:
    offset: int      # in the file (absolute addresses in the static module's)
    size: int
    type: int


@dataclass
class Cro:
    data: bytes
    h: dict = field(default_factory=dict)
    name: str = ""
    segments: list = field(default_factory=list)

    @classmethod
    def parse(cls, data: bytes) -> "Cro":
        if len(data) < HEADER_SIZE or data[0x80:0x84] not in (b"CRO0", b"CRS0"):
            raise CroError("not a CRO/CRS")
        c = cls(data)
        c.h = {name: _u32(data, 0x80 + 4 * i) for i, name in enumerate(FIELDS)}
        c.name = _cstr(data, c.h["ModuleNameOffset"]) if c.h["ModuleNameSize"] else ""
        c.segments = [Segment(*struct.unpack_from("<III", data, c.h["SegmentTableOffset"] + 12 * i))
                      for i in range(c.h["SegmentNum"])]
        return c

    # ── tables ──
    def _table(self, field_: str, size: int):
        off, num = self.h[field_ + "TableOffset"], self.h[field_ + "Num"]
        return [self.data[off + size * i: off + size * (i + 1)] for i in range(num)]

    def internal_relocations(self):
        """(target tag, type, symbol segment, addend)"""
        return [(_u32(e, 0), e[4], e[5], _u32(e, 8)) for e in self._table("InternalRelocation", 12)]

    def external_relocation(self, offset: int):
        """The batch of external relocations at `offset` (an offset into the file): [(target tag, type, addend)]."""
        out = []
        while True:
            tag, typ, end, _resolved, _r, addend = struct.unpack_from("<IBBBBI", self.data, offset)
            out.append((tag, typ, addend))
            if end:
                return out
            offset += 12

    def import_modules(self):
        """[(module name, [(index, batch offset)], [(symbol tag, batch offset)])]"""
        out = []
        for e in self._table("ImportModule", 20):
            name_off, idx_off, idx_num, anon_off, anon_num = struct.unpack("<5I", e)
            indexed = [struct.unpack_from("<II", self.data, idx_off + 8 * i) for i in range(idx_num)]
            anon = [struct.unpack_from("<II", self.data, anon_off + 8 * i) for i in range(anon_num)]
            out.append((_cstr(self.data, name_off), indexed, anon))
        return out

    def named_imports(self):
        """[(name, batch offset)]"""
        return [(_cstr(self.data, _u32(e, 0)), _u32(e, 4)) for e in self._table("ImportNamedSymbol", 8)]

    def named_exports(self):
        """[(name, symbol tag)]"""
        return [(_cstr(self.data, _u32(e, 0)), _u32(e, 4)) for e in self._table("ExportNamedSymbol", 8)]

    def indexed_exports(self):
        return [_u32(e, 0) for e in self._table("ExportIndexedSymbol", 4)]

    # ── addresses ──
    def segment_base(self, index: int, slot: int | None) -> int | None:
        """A segment's address: the static module's are absolute; a module's text/rodata at slot + its offset, its
        data and bss unknown (None)."""
        seg = self.segments[index]
        if slot is None:
            return seg.offset
        if seg.type in (SEG_DATA, SEG_BSS):
            return None
        return slot + seg.offset if seg.offset else None

    def tag_address(self, tag: int, slot: int | None) -> int | None:
        index, off = tag & 0xF, tag >> 4
        if index >= len(self.segments) or off >= self.segments[index].size:
            return None
        base = self.segment_base(index, slot)
        return None if base is None else base + off

    def tag_file_offset(self, tag: int) -> int | None:
        """Where a tag of a module's own text/rodata is in its file."""
        index, off = tag & 0xF, tag >> 4
        if index >= len(self.segments):
            return None
        seg = self.segments[index]
        if seg.type in (SEG_DATA, SEG_BSS) or off >= seg.size:
            return None
        return seg.offset + off

    def crc32(self) -> int:
        return zlib.crc32(self.data) & 0xFFFFFFFF


def static_import_targets(crs: Cro) -> set[int]:
    """The code.bin's words that ldr:ro writes when a module is loaded (the static module's imports)."""
    out = set()
    for _name, indexed, anon in crs.import_modules():
        for _x, batch in indexed + anon:
            for tag, typ, _addend in crs.external_relocation(batch):
                a = crs.tag_address(tag, None)
                if a is not None:
                    out.add(a)
    for _name, batch in crs.named_imports():
        for tag, _typ, _addend in crs.external_relocation(batch):
            a = crs.tag_address(tag, None)
            if a is not None:
                out.add(a)
    return out


@dataclass
class Module:
    cro: Cro
    slot: int
    image: bytearray = None            # the file's text|rodata span, relocated at the slot
    image_base: int = 0                # the slot address of image[0]
    text: tuple = (0, 0)               # [start, end) of the text at the slot
    nofold: set = field(default_factory=set)
    pointers: dict = field(default_factory=dict)   # code addresses its relocations hold -> "arm"/"thumb"
    exports: dict = field(default_factory=dict)    # code addresses of its exports (named, indexed, control) -> mode
    # every code address its relocations hold (Thumb bit off; those in its .data too) -> the slot addresses of the
    # words that hold it. A word in the code itself may be one of a jump table's (`ldr pc, [pc, rI, lsl #2]` and the
    # table of absolute addresses after it): a case of a function, not a function (recompile.jump_table_cases)
    pointer_sites: dict = field(default_factory=dict)


def _mode(value: int) -> tuple[int, str]:
    return (value & ~1, "thumb") if value & 1 else (value, "arm")


def relocate(cro: Cro, slot: int, crs: Cro) -> Module:
    """`cro` at `slot`, its imports from the static module `crs` applied, as the native runtime's ldr:ro does it."""
    m = Module(cro, slot)
    spans = [s for s in cro.segments if s.type in (SEG_TEXT, SEG_RODATA) and s.size and s.offset]
    if not spans:
        raise CroError(f"{cro.name}: no code")
    start = min(s.offset for s in spans)
    end = max(s.offset + s.size for s in spans)
    m.image = bytearray(cro.data[start:end])
    m.image_base = slot + start
    text = [s for s in cro.segments if s.type == SEG_TEXT and s.size and s.offset]
    m.text = (slot + text[0].offset, slot + text[0].offset + text[0].size)

    def put(tag: int, value: int | None) -> None:
        off = cro.tag_file_offset(tag)
        if off is not None and value is not None and m.text[0] <= (value & ~1) < m.text[1]:
            m.pointer_sites.setdefault(value & ~1, []).append(slot + off)
        if off is None or not start <= off < end:
            return                                   # (into .data: not code, not this image)
        a = slot + off
        if value is None:
            m.nofold.add(a)
            return
        struct.pack_into("<I", m.image, off - start, value & 0xFFFFFFFF)
        m.nofold.discard(a)
        if m.text[0] <= (value & ~1) < m.text[1]:
            m.pointers.setdefault(*_mode(value))

    for tag, typ, symseg, addend in cro.internal_relocations():
        if typ != ABS32:
            raise CroError(f"{cro.name}: internal relocation of type {typ}")
        base = cro.segment_base(symseg, slot) if symseg < len(cro.segments) else None
        put(tag, None if base is None else base + addend)
    static_indexed = crs.indexed_exports()
    for mod_name, indexed, anon in cro.import_modules():
        resolved = []
        for index, batch in indexed:
            ok = mod_name == crs.name and index < len(static_indexed)
            resolved.append((crs.tag_address(static_indexed[index], None) if ok else None, batch))
        for symbol_tag, batch in anon:
            resolved.append((crs.tag_address(symbol_tag, None) if mod_name == crs.name else None, batch))
        # (a symbol of another module than the static one is known only when both are loaded: read at run time)
        for symbol, batch in resolved:
            for tag, typ, addend in cro.external_relocation(batch):
                if typ != ABS32:
                    raise CroError(f"{cro.name}: import relocation of type {typ}")
                put(tag, None if symbol is None else symbol + addend)
    for _name, batch in cro.named_imports():
        for tag, _typ, _addend in cro.external_relocation(batch):
            put(tag, None)
    for _name, tag in cro.named_exports():
        a = cro.tag_address(tag, slot)
        if a is not None and m.text[0] <= (a & ~1) < m.text[1]:
            m.exports.setdefault(*_mode(a))
    for tag in cro.indexed_exports():
        a = cro.tag_address(tag, slot)
        if a is not None and m.text[0] <= (a & ~1) < m.text[1]:
            m.exports.setdefault(*_mode(a))
    for f in ("UnkSegmentTag", "OnLoadSegmentTag", "OnExitSegmentTag", "OnUnresolvedSegmentTag"):
        tag = cro.h[f]
        if tag != 0xFFFFFFFF:
            a = cro.tag_address(tag, slot)
            if a is not None and m.text[0] <= (a & ~1) < m.text[1]:
                m.exports.setdefault(*_mode(a))
    return m


def assign_slots(cros: list[Cro]) -> dict[str, int]:
    """Each module's slot: by name, one after the other from SLOT_BASE (the same order on every machine)."""
    slots, at = {}, SLOT_BASE
    for c in sorted(cros, key=lambda c: c.name):
        slots[c.name] = at
        at += (c.h["FileSize"] + SLOT_ALIGN - 1) // SLOT_ALIGN * SLOT_ALIGN
    return slots


def read_modules(images: list[str], folder: str) -> tuple[Cro, list[Cro]]:
    """The static module and every module of `folder`, each from the first image that has it (an update's RomFS
    before the base game's, as the game mounts them)."""
    import romfs_image
    names: list[str] = []
    for image in images:
        with open(image, "rb") as f:
            listed = romfs_image.RomFs(f, romfs_image.romfs_offset(f)).list_dir(folder) or []
        names += [n for n in listed if n.lower().endswith(".cro") and n not in names]
    crs = romfs_image.read_file(images, f"{folder}/static.crs")
    if crs is None:
        raise CroError(f"{folder}/static.crs: not in the game")
    mods = [Cro.parse(romfs_image.read_file(images, f"{folder}/{n}")) for n in sorted(names)]
    return Cro.parse(crs), mods


@dataclass
class GameModules:
    crs: Cro
    modules: list          # [Module]
    nofold: set            # the code.bin's import slots and the modules' run-time words


def add_static_imports(crs: Cro, modules: list) -> int:
    """The code a module gives the static module by position (the static module's anonymous imports of it: the code.bin's
    import words, its vtables' among them, that ldr:ro fills when the module loads) is an entry point of the module, as
    its named and indexed exports are. Nothing of the module's own names it, so without this the interpreter ran it
    (MHXX v1.0's roVillage: 198 of its 205; 1,657 in XX's modules, 1,025 in Generations'). Returns how many were added."""
    by_name = {m.cro.name: m for m in modules}
    added = 0
    for name, _indexed, anon in crs.import_modules():
        m = by_name.get(name)
        if m is None:
            continue
        for tag, _batch in anon:
            a = m.cro.tag_address(tag, m.slot)
            if a is not None and m.text[0] <= (a & ~1) < m.text[1] and (a & ~1) not in m.exports:
                m.exports.setdefault(*_mode(a))
                added += 1
    return added


def game_modules(images: list[str], folder: str, log=print) -> GameModules:
    """Everything build_game.py needs of the game's modules: each one relocated at its slot."""
    crs, cros = read_modules(images, folder)
    slots = assign_slots(cros)
    modules = [relocate(c, slots[c.name], crs) for c in cros]
    add_static_imports(crs, modules)
    nofold = static_import_targets(crs)
    for m in modules:
        nofold |= m.nofold
    log(f"modules: {len(modules)} in {folder}, 0x{sum(m.text[1] - m.text[0] for m in modules):X} bytes of code at "
        f"0x{SLOT_BASE:08X}-0x{max(m.slot + m.cro.h['FileSize'] for m in modules):08X}; "
        f"{len(static_import_targets(crs))} import slots in the code.bin")
    return GameModules(crs, modules, nofold)


def cro_source(gm: GameModules | None) -> str:
    """cro_modules.c: the modules the library has recompiled, for the native runtime's ldr:ro (mh4n::FindCroSlot)."""
    mods = sorted(gm.modules, key=lambda m: m.slot) if gm else []
    names = ", ".join(f'"{m.cro.name}"' for m in mods) or "0"
    crc = ", ".join(f"0x{m.cro.crc32():08x}u" for m in mods) or "0"
    slot = ", ".join(f"0x{m.slot:08x}u" for m in mods) or "0"
    size = ", ".join(f"0x{m.cro.h['FileSize']:x}u" for m in mods) or "0"
    return f"""/* Written by tools/build_game.py (tools/cro.py): the game's .cro modules recompiled at their slots. */
#if defined(_WIN32)
#define CRO_EXPORT __declspec(dllexport)
#else
#define CRO_EXPORT __attribute__((visibility("default")))
#endif
CRO_EXPORT const unsigned rc_cro_count = {len(mods)}u;
CRO_EXPORT const char *const rc_cro_names[] = {{{names}}};
CRO_EXPORT const unsigned rc_cro_crc32[] = {{{crc}}};
CRO_EXPORT const unsigned rc_cro_slot[] = {{{slot}}};
CRO_EXPORT const unsigned rc_cro_size[] = {{{size}}};
"""


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("images", nargs="+", help="the update's dump first, then the base game's")
    ap.add_argument("--modules", required=True, help="the modules' folder in the RomFS")
    args = ap.parse_args(argv)
    gm = game_modules(args.images, args.modules)
    for m in sorted(gm.modules, key=lambda m: m.slot):
        print(f"{m.cro.name:20s} slot 0x{m.slot:08x} text 0x{m.text[0]:08x}-0x{m.text[1]:08x} nofold {len(m.nofold)} "
              f"code pointers {len(m.pointers)} exports {len(m.exports)} crc {m.cro.crc32():08x}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
