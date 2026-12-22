#!/usr/bin/env python3
"""Regression tests for the ELF32 -> .386 link path of tlink86.

usage: python3 test_elf32.py [LINKER [SRCDIR]]

LINKER defaults to ./tlink86 (run `make tlink86` first), SRCDIR (for the
io_cpm386.c test) to the folder of this script. Needs gcc (-m32) and ar.
"""
import os, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
LD = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "tlink86"))
SRC = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else HERE)
MAGIC = 0x50524F42
BASE = 0x100
failures = []


def check(name, cond, info=""):
    print(("ok   " if cond else "FAIL ") + name)
    if not cond:
        failures.append(name)
        if info:
            print("     " + info.strip().replace("\n", "\n     ")[:600])


def obj(name, text):
    with open(name + ".s", "w") as f:
        f.write(text + "\n")
    subprocess.run(["gcc", "-m32", "-c", name + ".s", "-o", name + ".o"], check=True)
    return name + ".o"


def lib(name, *members):
    if os.path.exists(name):
        os.remove(name)
    subprocess.run(["ar", "rcs", name, *members], check=True)
    return name


def rawlib(name, member):
    """An archive written by hand: ar itself rejects malformed members."""
    with open(member, "rb") as f:
        data = f.read()
    with open(name, "wb") as f:
        f.write(b"!<arch>\n" + (member + "/").encode().ljust(48)
                + str(len(data)).encode().ljust(10) + b"`\n" + data
                + b"\n" * (len(data) & 1))
    return name


def link(*inputs):
    """-> (exit status, or None on a hang; output; image or None)"""
    if os.path.exists("out.386"):
        os.remove("out.386")
    try:
        r = subprocess.run([LD, "-o", "out.386", *inputs], capture_output=True, timeout=10)
    except subprocess.TimeoutExpired:
        return None, "timeout", None
    img = None
    if r.returncode == 0 and os.path.exists("out.386"):
        with open("out.386", "rb") as f:
            img = f.read()
    return r.returncode, (r.stdout + r.stderr).decode("latin-1"), img


def word(img, addr):
    return struct.unpack_from("<I", img, 32 + addr - BASE)[0]


def probe(img, tag, n=1):
    """The n words following the marker MAGIC, tag in .data."""
    at = img.index(struct.pack("<II", MAGIC, tag)) + 8
    return struct.unpack_from("<%dI" % n, img, at)


def prb(tag, *syms):
    return ".data\n.balign 4\n.long %d, %d, %s\n" % (MAGIC, tag, ", ".join(syms))


def callee(img, addr_of_call):
    """Target of the call rel32 instruction at addr_of_call."""
    return (addr_of_call + 5 + word(img, addr_of_call + 1)) & 0xFFFFFFFF


def linked(name, *inputs):
    rc, out, img = link(*inputs)
    check(name + ": links", rc == 0 and img is not None, "rc=%s %s" % (rc, out))
    return img


def fails(name, needle, *inputs):
    rc, out, _ = link(*inputs)
    check(name, rc is not None and rc > 0 and needle in out, "rc=%s %s" % (rc, out))
    return out


def t_weak():
    a = obj("w_a", """.text
.globl _start
_start: ret
.weak wf
wf: ret
c1: call wf
.data
.weak wv
wv: .long 111
lv: .long 5
""" + prb(1, "wv", "c1", "lv", "wf"))
    b = obj("w_b", """.text
.globl wf
wf: ret
.data
.globl wv
wv: .long 222
.globl lv
lv: .long 6
""" + prb(2, "wv", "wf", "lv"))
    for order, files in (("weak first", (a, b)), ("strong first", (b, a))):
        img = linked("1 " + order, *files)
        if not img:
            continue
        wv, c1, lv, wf = probe(img, 1, 4)
        swv, swf, slv = probe(img, 2, 3)
        check("1 %s: own data reference uses the strong definition" % order,
              wv == swv and word(img, wv) == 222)
        check("1 %s: own call uses the strong definition" % order,
              wf == swf and callee(img, c1) == swf)
        check("1 %s: a local symbol stays local" % order, lv != slv and word(img, lv) == 5)


def t_common():
    c = obj("c_c", ".text\n.globl _start\n_start: ret\n.comm x,4,4\n" + prb(1, "x"))
    d = obj("c_d", ".data\n.globl x\nx: .long 77\n" + prb(2, "x"))
    w = obj("c_w", ".data\n.weak x\nx: .long 33\n" + prb(3, "x"))
    for order, files in (("COMMON first", (c, d)), ("definition first", (d, c))):
        files = files if files[0] == c else (d, c)
        img = linked("2 " + order, *files)
        if not img:
            continue
        p1, p2 = probe(img, 1)[0], probe(img, 2)[0]
        check("2 %s: one storage, the initialised one" % order,
              p1 == p2 and word(img, p2) == 77, "%#x %#x" % (p1, p2))
    for order, files in (("COMMON, weak", (c, w)), ("weak, COMMON", (w, c))):
        img = linked("2 " + order, *files)
        if not img:
            continue
        p1, p3 = probe(img, 1)[0], probe(img, 3)[0]
        check("2 %s: COMMON beats weak" % order,
              p1 == p3 and p1 - BASE >= len(img) - 32, "%#x %#x" % (p1, p3))


def t_weakundef():
    a = obj("u_a", """.text
.globl _start
_start: ret
c1: call gone
.weak gone
""" + prb(1, "gone", "c1"))
    b = obj("u_b", prb(2, "gone"))
    m = obj("u_m", ".data\n.globl gone\ngone: .long 0x600DF00D\n")
    l = lib("u.a", m)
    for name, files in (("alone", (a,)), ("with archive", (a, l))):
        img = linked("3 weak undefined " + name, *files)
        if not img:
            continue
        v, c1 = probe(img, 1, 2)
        check("3 %s: resolves to 0" % name, v == 0 and callee(img, c1) == 0, hex(v))
        check("3 %s: member not pulled" % name, struct.pack("<I", 0x600DF00D) not in img)
    for order, files in (("weak first", (a, b, l)), ("strong first", (b, a, l))):
        img = linked("3 %s, strong elsewhere" % order, *files)
        if img:
            v = probe(img, 1)[0]
            check("3 %s: strong reference pulls the member" % order,
                  v == probe(img, 2)[0] and word(img, v) == 0x600DF00D, hex(v))
    fails("3 strong reference to a missing symbol fails", "undefined symbol: gone", a, b)


def t_dup():
    a = obj("d_a", ".text\n.globl _start\n_start: ret\n.data\n.globl foo\nfoo: .long 1\n")
    b = obj("d_b", ".data\n.globl foo\nfoo: .long 2\n")
    fails("4 duplicate strong definitions", "multiple definition of foo", a, b)
    main = obj("d_m", ".text\n.globl _start\n_start: ret\n.data\n.globl bar\nbar: .long 1\n.long need\n")
    mem = obj("d_n", ".data\n.globl need\nneed: .long 3\n.globl bar\nbar: .long 4\n")
    fails("4 archive member redefines a strong symbol", "multiple definition of bar",
          main, lib("d.a", mem))
    k1 = obj("d_k1", ".text\n.globl _start\n_start: ret\n.globl k\n.set k, 42\n")
    k2 = obj("d_k2", ".globl k\n.set k, 42\n")
    linked("4 equal absolute definitions are allowed", k1, k2)
    grp = '.section .text.g,"axG",@progbits,g,comdat\n.globl g\ng: ret\n'
    g1 = obj("d_g1", ".text\n.globl _start\n_start: call g\n" + grp)
    g2 = obj("d_g2", grp)
    linked("4 COMDAT copies are allowed", g1, g2)
    u = obj("d_u", ".text\n.globl _start\n_start: ret\n.data\n.globl _end\n_end: .long 9\n"
            + prb(1, "_end"))
    img = linked("4 an object may define _end", u)
    if img:
        check("4 the object's _end wins", word(img, probe(img, 1)[0]) == 9)


def t_commonsize():
    a = obj("s_a", ".text\n.globl _start\n_start: ret\n.comm x,4,4\n" + prb(1, "x", "_end"))
    b = obj("s_b", ".comm x,200,64\n.comm y,4,4\n" + prb(2, "x", "y"))
    for order, files in (("small first", (a, b)), ("large first", (b, a))):
        img = linked("5 " + order, *files)
        if not img:
            continue
        x, end = probe(img, 1, 2)
        x2, y = probe(img, 2, 2)
        check("5 %s: one x, 64-aligned" % order, x == x2 and x % 64 == 0, hex(x))
        check("5 %s: x has 200 bytes" % order,
              end - x >= 200 and (y >= x + 200 or y + 4 <= x), "x=%#x y=%#x end=%#x" % (x, y, end))


def t_arsize():
    a = obj("z_a", ".text\n.globl _start\n_start: ret\n")
    for size in (2**32 - 60, 2**32 - 59, 2**32 - 1, 9999999999, 1000):
        with open("z.a", "wb") as f:
            f.write(b"!<arch>\n" + b"m.o/".ljust(48) + str(size).encode().ljust(10) + b"`\n")
            f.write(b"\0" * 8)
        fails("6 archive member size %d" % size, "truncated archive", a, "z.a")


def t_malformed():
    src = """.text
.globl _start
_start: ret
.globl f
f: call ext
.data
.long f
"""
    good = open(obj("m_good", src), "rb").read()
    ext = obj("m_ext", ".text\n.globl ext\next: ret\n")
    linked("7 the unmodified object", "m_good.o", ext)

    shoff = struct.unpack_from("<I", good, 32)[0]
    shnum = struct.unpack_from("<H", good, 48)[0]
    hdr = [list(struct.unpack_from("<10I", good, shoff + 40 * i)) for i in range(shnum)]
    text = next(i for i in range(shnum) if hdr[i][2] & 4 and hdr[i][5])
    symtab = next(i for i in range(shnum) if hdr[i][1] == 2)
    strtab = hdr[symtab][6]
    rel = next(i for i in range(shnum) if hdr[i][1] == 9 and hdr[i][7] == text)
    sym1 = hdr[symtab][4] + 16
    rel0 = hdr[rel][4]

    def sh(i, field):
        return shoff + 40 * i + 4 * field

    huge = 0xFFFFFFF0
    cases = {
        "e_shoff": [(32, "<I", huge)],
        "e_shentsize": [(46, "<H", 8)],
        "e_shstrndx": [(50, "<H", 200)],
        "sh_offset": [(sh(text, 4), "<I", huge)],
        "sh_size": [(sh(text, 5), "<I", huge)],
        "sh_name": [(sh(text, 0), "<I", huge)],
        "symtab offset": [(sh(symtab, 4), "<I", huge)],
        "symtab size": [(sh(symtab, 5), "<I", huge)],
        "symtab link": [(sh(symtab, 6), "<I", 999)],
        "strtab offset": [(sh(strtab, 4), "<I", huge)],
        "strtab size": [(sh(strtab, 5), "<I", huge)],
        "st_name": [(sym1 + 16 * i, "<I", 0x7FFFFF00) for i in range(hdr[symtab][5] // 16 - 1)],
        "st_shndx": [(sym1 + 14, "<H", 0x1000)],
        "rel offset": [(sh(rel, 4), "<I", huge)],
        "r_offset far": [(rel0, "<I", 0x00400000)],
        "r_offset wrapping": [(rel0, "<I", huge)],
        "r_offset at the end": [(rel0, "<I", hdr[text][5] - 3)],
        "symbol index": [(rel0 + 4, "<I", 0xFFFFFF02)],
    }
    for name, patches in cases.items():
        bad = bytearray(good)
        for off, fmt, val in patches:
            struct.pack_into(fmt, bad, off, val)
        with open("m_bad.o", "wb") as f:
            f.write(bad)
        fails("7 object with bad " + name, "malformed", "m_bad.o", ext)
        fails("7 archive member with bad " + name, "malformed",
              obj("m_main", ".text\n.globl _start\n_start: call f\n"),
              rawlib("m.a", "m_bad.o"), ext)
    with open("m_bad.o", "wb") as f:
        f.write(good[:200])
    fails("7 truncated object", "malformed", "m_bad.o", ext)


def t_overflow():
    a = obj("o_a", "".join(".globl s%d\ns%d:\n" % (i, i) for i in range(8300))
            + "ret\n.globl _start\n_start: ret\n")
    out = fails("8 symbol table overflow is fatal", "symbol table overflow", a)
    check("8 the message is printed once", out.count("overflow") == 1,
          "%d times" % out.count("overflow"))


HARNESS = r"""
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "io.c"
static u8 *dma; static u32 nrec, exact;
static u16 mock(int func, u32 info) {
    u8 *p = (u8 *)(unsigned long)info;
    if (func == 26) dma = p;
    if (func == 239) { memcpy(p + 32, &exact, 4); return 0; }
    if (func == 33) {
        u32 r = p[33] | p[34] << 8 | (u32)p[35] << 16;
        if (r >= nrec) return 1;
        memset(dma, 'x', 128);
    }
    return 0;
}
int tlink_main(int c, char **v) { (void)c; (void)v; return 0; }
int main(int argc, char **argv) {
    (void)argc;
    nrec = (u32)strtoul(argv[1], 0, 0); exact = (u32)strtoul(argv[2], 0, 0);
    u32 len = 0;
    if (!tl_read_file("A.O", &len)) return 1;
    printf("%u\n", len);
    return 0;
}
"""


def t_length():
    src = open(os.path.join(SRC, "io_cpm386.c")).read()
    start = src.index("static u16 bdos(")
    end = src.index("\n}\n", start) + 3
    src = (src[:start] + "static u16 mock(int, u32);\n"
           "static u16 bdos(int f, u32 i) { return mock(f, i); }\n" + src[end:])
    with open("io.c", "w") as f:
        f.write(src)
    with open("tlink_io.h", "w") as f:
        f.write(open(os.path.join(SRC, "tlink_io.h")).read())
    with open("harness.c", "w") as f:
        f.write(HARNESS)
    subprocess.run(["gcc", "-w", "-no-pie", "-fno-pie", "-D_start=cpm_start",
                    "harness.c", "-o", "harness"], check=True)
    for nrec, exact, want in ((3, 300, 300), (3, 384, 384), (3, 257, 257),
                              (3, 256, 384), (3, 5, 384), (3, 0, 384),
                              (3, 385, 384), (3, 0xFFFFFFFF, 384), (0, 0, 0)):
        r = subprocess.run(["./harness", str(nrec), str(exact)], capture_output=True, text=True)
        got = r.stdout.strip()
        check("9 %d records, TDOS_GET_LEN %#x -> %d" % (nrec, exact, want),
              got == str(want), "got %r rc=%d" % (got, r.returncode))


with tempfile.TemporaryDirectory() as tmp:
    os.chdir(tmp)
    for t in (t_weak, t_common, t_weakundef, t_dup, t_commonsize, t_arsize,
              t_malformed, t_overflow, t_length):
        try:
            t()
        except Exception as e:
            check(t.__name__ + " raised", False, repr(e))
    os.chdir("/")
print("%d failure(s)" % len(failures))
sys.exit(1 if failures else 0)
