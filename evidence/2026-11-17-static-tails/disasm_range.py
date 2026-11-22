#!/usr/bin/env python3
"""Disassemble a VA range from an ELF with capstone lite."""
import argparse
import re
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from elftools.elf.elffile import ELFFile

RIP_RE = re.compile(r"\[rip\s*([+-])\s*(0x[0-9a-f]+)\]")


def load_elf(path):
    f = open(path, "rb")
    e = ELFFile(f)
    secs = []
    for s in e.iter_sections():
        if s["sh_flags"] & 0x2 and s["sh_type"] != "SHT_NOBITS":
            secs.append((s["sh_addr"], s["sh_addr"] + s["sh_size"], s["sh_offset"]))
    return f, secs


def va2off(secs, va):
    for lo, hi, off in secs:
        if lo <= va < hi:
            return off + va - lo
    raise ValueError(f"VA {va:#x} not in a file-backed section")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("elf")
    ap.add_argument("start", type=lambda x: int(x, 0))
    ap.add_argument("end", type=lambda x: int(x, 0))
    ap.add_argument("--out", default=None)
    args = ap.parse_args()
    f, secs = load_elf(args.elf)
    off = va2off(secs, args.start)
    f.seek(off)
    data = f.read(args.end - args.start)
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    lines = []
    for a, sz, mn, op in md.disasm_lite(data, args.start):
        m = RIP_RE.search(op)
        suffix = ""
        if m:
            d = int(m.group(2), 16)
            tgt = a + sz + (d if m.group(1) == "+" else -d)
            suffix = f"  ; -> {tgt:#x}"
        lines.append(f"{a:#x}: {data[a-args.start:a-args.start+sz].hex():<24} {mn} {op}{suffix}")
    text = "\n".join(lines) + "\n"
    if args.out:
        open(args.out, "w").write(text)
        print(f"wrote {args.out} ({len(lines)} instructions)")
    else:
        print(text)


if __name__ == "__main__":
    main()
