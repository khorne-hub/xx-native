#!/usr/bin/env python3
"""The game's PICA geometry-shader programs as C, for the player's code library (tools/recomp/runtime/pica_native.h).

    python3 tools/pica_native.py --romfs ROMFS [--romfs ROMFS ...] -o pica_native.c

Reads the game's shader package (MH4U's system/ltshader/LtShaderPackage.lfx, MH3U's LtUserShader/LtUserShaderPackage.lfx)
from the first RomFS that has it (a RomFS image such as a game folder's romfs.bin, or a .3ds/.cci/.cia dump: the base
game's has it), finds its shader binaries (DVLB), and writes, for
each entry point of every binary that has a geometry shader, a C function that does what the CPU vertex path's
interpreter (native/src/gpu/cpuvertex/shader_interpreter.cpp) does: the same float operations in the same order,
the same register state. Entry points whose code the interpreter would run in a way a structured function cannot
follow (loops, jumps, breaks, scopes that end together, code past the binary) are left out: the interpreter runs
them. The output is made from the game's own code: it is never shared or committed, and build_game.py writes it into
the build directory only.
"""
from __future__ import annotations

import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import romfs_image  # noqa: E402

PACKAGE = "system/ltshader/LtShaderPackage.lfx"
# the shader package of each game, looked for in this order (MH3U keeps the same MT shader package elsewhere: before
# mh3u-perf its geometry shaders were all left to the interpreter, as no package was found)
PACKAGES = (PACKAGE, "LtUserShader/LtUserShaderPackage.lfx")

ARITH_NAMES = {0x00: "ADD", 0x01: "DP3", 0x02: "DP4", 0x03: "DPH", 0x04: "DST", 0x05: "EX2", 0x06: "LG2", 0x07: "LIT",
               0x08: "MUL", 0x09: "SGE", 0x0A: "SLT", 0x0B: "FLR", 0x0C: "MAX", 0x0D: "MIN", 0x0E: "RCP", 0x0F: "RSQ",
               0x12: "MOVA", 0x13: "MOV", 0x18: "DPHI", 0x19: "DSTI", 0x1A: "SGEI", 0x1B: "SLTI", 0x2E: "CMP", 0x2F: "CMP"}
INVERTED = {0x18, 0x19, 0x1A, 0x1B}
NOP, END, BREAKC, CALL, CALLC, CALLU, IFU, IFC, LOOP, EMIT, SETEMIT, JMPC, JMPU, BREAK = (
    0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x20)
CMP_C = ["==", "!=", "<", "<=", ">", ">="]


class Unsupported(Exception):
    pass


def shader_binaries(package: bytes):
    """(code words, operand descriptors, [(type, main offset)]) of each DVLB in the package."""
    at = package.find(b"DVLB")
    while at >= 0:
        count = struct.unpack_from("<I", package, at + 4)[0]
        dvle = [at + o for o in struct.unpack_from(f"<{count}I", package, at + 8)]
        dvlp = at + 8 + 4 * count
        if package[dvlp:dvlp + 4] == b"DVLP":
            _version, code_off, code_words, desc_off, desc_count = struct.unpack_from("<5I", package, dvlp + 4)
            code = list(struct.unpack_from(f"<{code_words}I", package, dvlp + code_off))
            desc = [struct.unpack_from("<I", package, dvlp + desc_off + 8 * k)[0] for k in range(desc_count)]
            entries = []
            for e in dvle:
                if package[e:e + 4] == b"DVLE":
                    kind = package[e + 6]
                    main = struct.unpack_from("<I", package, e + 8)[0]
                    entries.append((kind, main))
            yield code, desc, entries
        at = package.find(b"DVLB", at + 4)


def fnv(words: list[int]) -> int:
    h = 0xcbf29ce484222325
    for w in words:
        for b in range(4):
            h ^= (w >> (8 * b)) & 0xFF
            h = (h * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
    return h


def f32(x: float) -> str:
    return f"{x:.1f}f"


class Generator:
    """One entry point's function body."""

    def __init__(self, code: list[int], desc: list[int]):
        self.code, self.desc = code, desc
        self.lines: list[str] = []
        self.depth = 0
        self.temp = 0
        self.loops = 0  # loops open around the code being written (the interpreter's loop stack holds 4)
        # jumps out of a region, made gotos: only outside every scope, to a word outside every scope (wanted: their
        # targets; emitted: the labels written)
        self.wanted: set[int] = set()
        self.emitted: set[int] = set()

    def out(self, line: str) -> None:
        self.lines.append("    " * (self.depth + 1) + line)

    # ---- operands
    def source(self, value: int, address: int) -> str:
        if value < 0x10:
            return f"s->input[{value}]"
        if value < 0x20:
            return f"s->temporary[{value - 0x10}]"
        index = value - 0x20
        if address == 0:
            return f"s->uniform_f[{index}]"
        return f"pn_uniform(s, {index}, {address})"

    def dest(self, value: int) -> str:
        return f"s->output[*s->output_bank][{value}]" if value < 0x10 else f"s->temporary[{value - 0x10}]"

    def load(self, name: str, ptr: str, selectors: list[int], negate: bool) -> None:
        self.out(f"const float *{name}p = {ptr};")
        sign = "-" if negate else ""
        self.out(f"const float {name}[4] = {{{', '.join(f'{sign}{name}p[{k}]' for k in selectors)}}};")

    def desc_word(self, desc_id: int) -> int:
        if desc_id >= len(self.desc):
            raise Unsupported(f"operand descriptor {desc_id} past the binary's {len(self.desc)}")
        return self.desc[desc_id]

    # ---- one arithmetic or multiply-add instruction
    def arithmetic(self, pc: int, word: int) -> None:
        op = word >> 26
        self.out(f"{{ /* {pc}: {word:08x} */")
        self.depth += 1
        if op >= 0x30:
            inverted = op < 0x38
            d = self.desc_word(word & 0x1F)
            address = (word >> 22) & 3
            src1 = (word >> 17) & 0x1F
            src2 = ((word >> 12) & 0x1F) if inverted else ((word >> 10) & 0x7F)
            src3 = ((word >> 5) & 0x7F) if inverted else ((word >> 5) & 0x1F)
            self.load("a", self.source(src1, 0), [(d >> (11 - 2 * k)) & 3 for k in range(4)], bool((d >> 4) & 1))
            self.load("b", self.source(src2, 0 if inverted else address), [(d >> (20 - 2 * k)) & 3 for k in range(4)],
                      bool((d >> 13) & 1))
            self.load("c", self.source(src3, address if inverted else 0), [(d >> (29 - 2 * k)) & 3 for k in range(4)],
                      bool((d >> 22) & 1))
            self.out(f"float *d = {self.dest((word >> 24) & 0x1F)};")
            for k in range(4):
                if d & (8 >> k):
                    self.out(f"d[{k}] = pn_mul(a[{k}], b[{k}]) + c[{k}];")
        else:
            name = ARITH_NAMES.get(op)
            if name is None or name in ("DST", "DSTI", "LIT"):
                raise Unsupported(f"instruction {word:08x} at {pc}")
            inverted = op in INVERTED
            d = self.desc_word(word & 0x7F)
            address = (word >> 19) & 3
            src1 = ((word >> 14) & 0x1F) if inverted else ((word >> 12) & 0x7F)
            src2 = ((word >> 7) & 0x7F) if inverted else ((word >> 7) & 0x1F)
            self.load("a", self.source(src1, 0 if inverted else address), [(d >> (11 - 2 * k)) & 3 for k in range(4)],
                      bool((d >> 4) & 1))
            self.load("b", self.source(src2, address if inverted else 0), [(d >> (20 - 2 * k)) & 3 for k in range(4)],
                      bool((d >> 13) & 1))
            mask = [k for k in range(4) if d & (8 >> k)]
            if name == "CMP":
                cx, cy = (word >> 24) & 7, (word >> 21) & 7
                if cx > 5 or cy > 5:
                    raise Unsupported(f"CMP with compare mode {cx}/{cy} at {pc}")
                self.out(f"s->conditional[0] = a[0] {CMP_C[cx]} b[0];")
                self.out(f"s->conditional[1] = a[1] {CMP_C[cy]} b[1];")
            elif name == "MOVA":
                for k in mask:
                    if k < 2:
                        self.out(f"s->address[{k}] = pn_f2s(a[{k}]);")
            else:
                self.out(f"float *d = {self.dest((word >> 21) & 0x1F)};")
                if name in ("DP3", "DP4", "DPH", "DPHI"):
                    n = 3 if name == "DP3" else 4
                    terms = ["a[0]", "a[1]", "a[2]", "1.0f" if name in ("DPH", "DPHI") else "a[3]"]
                    self.out("float dot = 0.0f;")
                    for k in range(n):
                        self.out(f"dot = dot + pn_mul({terms[k]}, b[{k}]);")
                    for k in mask:
                        self.out(f"d[{k}] = dot;")
                elif name in ("RCP", "RSQ", "EX2", "LG2"):
                    expr = {"RCP": "1.0f / a[0]", "RSQ": "1.0f / sqrtf(a[0])", "EX2": "s->exp2(a[0])",
                            "LG2": "s->log2(a[0])"}[name]
                    self.out(f"const float r = {expr};")
                    for k in mask:
                        self.out(f"d[{k}] = r;")
                else:
                    expr = {"ADD": "a[{k}] + b[{k}]", "MUL": "pn_mul(a[{k}], b[{k}])", "FLR": "floorf(a[{k}])",
                            "MAX": "(a[{k}] > b[{k}]) ? a[{k}] : b[{k}]", "MIN": "(a[{k}] < b[{k}]) ? a[{k}] : b[{k}]",
                            "MOV": "a[{k}]", "SGE": "(a[{k}] >= b[{k}]) ? 1.0f : 0.0f",
                            "SGEI": "(a[{k}] >= b[{k}]) ? 1.0f : 0.0f", "SLT": "(a[{k}] < b[{k}]) ? 1.0f : 0.0f",
                            "SLTI": "(a[{k}] < b[{k}]) ? 1.0f : 0.0f"}[name]
                    for k in mask:
                        self.out(f"d[{k}] = {expr.format(k=k)};")
        self.depth -= 1
        self.out("}")

    @staticmethod
    def condition(word: int) -> str:
        refx, refy, op = (word >> 25) & 1, (word >> 24) & 1, (word >> 22) & 3
        x, y = f"s->conditional[0] == {refx}", f"s->conditional[1] == {refy}"
        return [f"({x}) || ({y})", f"({x}) && ({y})", x, y][op]

    # ---- a region of code: [start, end), run from start; True when every way through it reaches END. `loop`: the label
    # of the loop whose body the region is (not inside an if or a call in it): a BREAK or BREAKC there leaves that loop
    def block(self, start: int, end: int, scope_ends: list[int], loop: str | None = None) -> bool:
        pc = start
        while pc < end:
            if pc >= len(self.code) or pc >= 4095:  # (the interpreter takes the last word of memory as END)
                raise Unsupported(f"the code runs past the binary at {pc}")
            if pc in self.wanted:
                if scope_ends or loop is not None:
                    raise Unsupported(f"a jump into a scope at {pc}")
                self.out(f"pn_at_{pc}:;")
                self.emitted.add(pc)
            word = self.code[pc]
            op = word >> 26
            if op in ARITH_NAMES or op >= 0x30:
                self.arithmetic(pc, word)
            elif op == NOP:
                pass
            elif op == END:
                self.out(f"return 1; /* {pc}: end */")
                # (outside every scope, the words a goto still wants in this region come next: only it reaches them)
                later = [t for t in self.wanted - self.emitted if pc < t < end]
                if later and not scope_ends and loop is None:
                    pc = min(later)
                    continue
                return True
            elif op == EMIT:
                self.out(f"if (!s->emit(s->ctx)) return -{1 + pc};")
                self.out("*s->output_bank = !*s->output_bank;")
            elif op == SETEMIT:
                self.out(f"if (!s->setemit(s->ctx, {(word >> 24) & 3}u, {(word >> 23) & 1}u, {(word >> 22) & 1}u)) "
                         f"return -{1 + pc};")
            elif op in (IFU, IFC, CALL, CALLU, CALLC):
                num, dst = word & 0xFF, (word >> 10) & 0xFFF
                if op == IFU:
                    cond = f"s->uniform_b[{(word >> 22) & 0xF}]"
                elif op == CALLU:
                    cond = f"s->uniform_b[{(word >> 22) & 0xF}]"
                elif op in (IFC, CALLC):
                    cond = self.condition(word)
                else:
                    cond = "1"
                if op in (IFU, IFC):
                    # then [pc + 1, dst), else [dst, dst + num), on at dst + num; the interpreter closes an if scope at
                    # its else address, one scope an instruction: a scope that ends where another one ends is refused
                    if not (pc < dst and dst + num <= end):
                        raise Unsupported(f"an if at {pc} whose scope is not inside its block")
                    if dst in scope_ends or (num and dst + num in scope_ends):
                        raise Unsupported(f"an if at {pc} whose scope ends with another one")
                    self.out(f"if ({cond}) {{ /* {pc} */")
                    self.depth += 1
                    then_ends = self.block(pc + 1, dst, scope_ends + [dst])
                    self.depth -= 1
                    self.out("} else {")
                    self.depth += 1
                    else_ends = self.block(dst, dst + num, scope_ends + [dst + num]) if num else False
                    self.depth -= 1
                    self.out("}")
                    if then_ends and else_ends:
                        return True
                    pc = dst + num
                    continue
                # a call: [dst, dst + num), then back to pc + 1
                if len(scope_ends) >= 6:
                    raise Unsupported(f"calls nested too deep at {pc}")
                if dst + num in scope_ends or dst + num > len(self.code) or num == 0:
                    raise Unsupported(f"a call at {pc} whose scope ends with another one")
                self.out(f"if ({cond}) {{ /* {pc}: call {dst}..{dst + num} */")
                self.depth += 1
                self.block(dst, dst + num, scope_ends + [dst + num])
                self.depth -= 1
                self.out("}")
            elif op in (JMPC, JMPU):
                # a jump forward inside the region: the words it passes run only when it is not taken. (The
                # interpreter checks its scopes against the word after the jump, not its target: a jump that is the
                # last word of a scope, or that lands on a scope's end, is refused; so is one back.)
                dst = (word >> 10) & 0xFFF
                if op == JMPC:
                    cond = self.condition(word)
                else:
                    cond = f"s->uniform_b[{(word >> 22) & 0xF}] == {0 if word & 1 else 1}"
                if pc < dst < len(self.code) and not (dst < end) and not scope_ends and loop is None:
                    # out of this region, outside every scope: a goto to the word, written when it comes
                    self.out(f"if ({cond}) goto pn_at_{dst}; /* {pc} */")
                    self.wanted.add(dst)
                    pc += 1
                    continue
                if not (pc < dst < end) or pc + 1 in scope_ends:
                    raise Unsupported(f"a jump at {pc} that does not stay inside its block")
                self.out(f"if (!({cond})) {{ /* {pc}: jump to {dst} */")
                self.depth += 1
                self.block(pc + 1, dst, scope_ends, loop)
                self.depth -= 1
                self.out("}")
                pc = dst
                continue
            elif op == LOOP:
                # LOOP i: the body [pc + 1, dst] run i.x + 1 times, aL from i.y by i.z after each run (Interpret's
                # loop stack: aL set to i.y, the previous aL taken after that, restored at the end only inside another
                # loop); BREAK and BREAKC in the body itself leave it after the same increment
                dst = (word >> 10) & 0xFFF
                if not (pc < dst and dst + 1 < end) or dst + 1 in scope_ends:
                    raise Unsupported(f"a loop at {pc} whose body is not inside its block")
                if self.loops >= 3 or len(scope_ends) >= 6:
                    raise Unsupported(f"loops nested too deep at {pc}")
                label = f"pn_loop_{pc}_{self.temp}"
                self.temp += 1
                self.out(f"{{ /* {pc}: loop to {dst} */")
                self.depth += 1
                self.out(f"const unsigned char *lp{self.loops} = s->uniform_i[{(word >> 22) & 3}];")
                self.out(f"s->address[2] = lp{self.loops}[1];")
                self.out(f"const int prev{self.loops} = (unsigned char)s->address[2];")
                self.out(f"unsigned char down{self.loops} = lp{self.loops}[0];")
                self.out(f"const unsigned char inc{self.loops} = lp{self.loops}[2];")
                self.out(f"s->address[2] = lp{self.loops}[1];")
                self.out("for (;;) {")
                self.depth += 1
                self.loops += 1
                body_ends = self.block(pc + 1, dst + 1, scope_ends + [dst + 1], label)
                self.loops -= 1
                self.out(f"s->address[2] += inc{self.loops};")
                self.out(f"if (down{self.loops}-- == 0) break;")
                self.depth -= 1
                self.out("}")
                self.out(f"{label}:;")
                if self.loops > 0:
                    self.out(f"s->address[2] = prev{self.loops};")
                self.depth -= 1
                self.out("}")
                if body_ends:
                    return True
                pc = dst + 1
                continue
            elif op in (BREAK, BREAKC):
                if loop is None or pc + 1 in scope_ends[:-1]:
                    raise Unsupported(f"a break at {pc} outside its loop's own body")
                cond = self.condition(word) if op == BREAKC else "1"
                k = self.loops - 1
                self.out(f"if ({cond}) {{ s->address[2] += inc{k}; goto {loop}; }} /* {pc}: break */")
            else:
                raise Unsupported(f"flow instruction {word:08x} at {pc}")
            pc += 1
        return False


PRELUDE = r"""/* Generated by tools/pica_native.py from the game's shader package: never share or commit this file. */
#include <limits.h>
#include <math.h>
#include "pica_native.h"

#if defined(_WIN32)
#define PN_EXPORT __declspec(dllexport)
#else
#define PN_EXPORT __attribute__((visibility("default")))
#endif

/* f24's multiplication: 0 x inf is 0 */
static inline float pn_mul(float a, float b) {
    float r = a * b;
    if (__builtin_isnan(r) && !__builtin_isnan(a) && !__builtin_isnan(b)) {
        r = 0.0f;
    }
    return r;
}

static const float pn_ones[4] = {1.0f, 1.0f, 1.0f, 1.0f};

/* a float uniform with relative addressing (address 1 a0.x, 2 a0.y, 3 aL) */
static inline const float *pn_uniform(const PicaNativeState *s, int index, int address) {
    int offset = s->address[address - 1];
    if (offset < -128 || offset > 127) {
        offset = 0;
    }
    index = (index + offset) & 0x7F;
    return index >= 96 ? pn_ones : s->uniform_f[index];
}

/* static_cast<s32>(float) as x86-64 does it: out of range and NaN give the most negative integer */
static inline int pn_f2s(float v) {
    if (!(v > -2147483648.0f && v < 2147483648.0f)) {
        return INT_MIN;
    }
    return (int)v;
}
"""


def generate(package: bytes) -> tuple[str, int, int]:
    """The C file, the functions in it and the entry points left out."""
    parts = [PRELUDE]
    table = []
    skipped = 0
    for b, (code, desc, entries) in enumerate(shader_binaries(package)):
        if not any(kind == 1 for kind, _ in entries):
            continue
        for kind, main in entries:
            g = Generator(code, desc)
            try:
                if not g.block(main, len(code), []):
                    raise Unsupported("a way through the code reaches no END")
                if g.wanted - g.emitted:
                    raise Unsupported("a jump to a word the function does not reach in order")
            except Unsupported:
                skipped += 1
                continue
            name = f"pn_{b}_{main}"
            parts.append(f"static int {name}(PicaNativeState *s) {{")
            parts.extend(g.lines)
            parts.append("    return 1;")
            parts.append("}\n")
            table.append(f"    {{{main}u, {len(code)}u, {len(desc)}u, {1 if kind == 1 else 0}u, 0x{fnv(code):016x}ull, "
                         f"0x{fnv(desc):016x}ull, {name}}},")
    parts.append("static const PicaNativeEntry pn_table[] = {")
    parts.extend(table if table else ["    {0u, 0u, 0u, 0u, 0ull, 0ull, 0},"])
    parts.append("};\n")
    parts.append("PN_EXPORT const PicaNativeEntry *pica_native_table(unsigned *count, unsigned *version) {")
    parts.append(f"    *count = {len(table)}u;")
    parts.append("    *version = PICA_NATIVE_VERSION;")
    parts.append("    return pn_table;")
    parts.append("}")
    return "\n".join(parts) + "\n", len(table), skipped


def find_package(romfs: list[str]) -> bytes | None:
    for name in PACKAGES:
        package = romfs_image.read_file(romfs, name)
        if package is not None:
            return package
    return None


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--romfs", action="append", required=True,
                    help="a RomFS image (a game folder's romfs.bin) or the base game's .3ds/.cci/.cia dump")
    ap.add_argument("-o", "--output", required=True)
    args = ap.parse_args(argv)
    package = find_package(args.romfs)
    if package is None:
        print(f"{' or '.join(PACKAGES)}: in none of {', '.join(args.romfs)}", file=sys.stderr)
        return 1
    text, functions, skipped = generate(package)
    with open(args.output, "w", encoding="ascii", newline="\n") as f:
        f.write(text)
    print(f"{args.output}: {functions} shader entry points as C ({skipped} left to the interpreter)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
