#!/usr/bin/env python3
"""Padding + linear-disassembly function boundary recovery for ELF .text."""
import argparse
import json
import re
import sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from elftools.elf.elffile import ELFFile

RIP_RE = re.compile(r"\[rip\s*([+-])\s*(0x[0-9a-f]+)\]")


class Text:
    def __init__(self, path):
        self.path = path
        f = open(path, "rb")
        self.elf = ELFFile(f)
        f.seek(0)
        self.data = f.read()
        sec = self.elf.get_section_by_name(".text")
        self.va = sec["sh_addr"]
        self.file_off = sec["sh_offset"]
        self.size = sec["sh_size"]
        self.end = self.va + self.size
        self.buf = self.data[self.file_off:self.file_off + self.size]

    def off(self, va):
        return va - self.va

    def byte(self, va):
        o = self.off(va)
        return self.buf[o] if 0 <= o < len(self.buf) else None

    def bytes(self, va, n):
        o = self.off(va)
        return self.buf[o:o + n]


def rip_target(addr, size, op):
    m = RIP_RE.search(op)
    if not m:
        return None
    d = int(m.group(2), 16)
    return addr + size + (d if m.group(1) == "+" else -d)


def pdump(text, start_va, count):
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    buf = text.bytes(start_va, count)
    return list(md.disasm_lite(buf, start_va))


def find_candidates(text, site, max_back=0x1000, min_pad=1):
    """Return nearest-first (candidate_start, pad_start, pad_len) list."""
    out = []
    i = text.off(site) - 1
    lo = max(0, text.off(site) - max_back)
    while i >= lo:
        if text.buf[i] != 0xcc:
            i -= 1
            continue
        # run of 0xcc ending at i (inclusive); candidate is i+1
        j = i
        while j >= lo and text.buf[j] == 0xcc:
            j -= 1
        pad_start = text.va + j + 1
        pad_len = i - j
        cand = text.va + i + 1
        if pad_len >= min_pad and cand < site:
            out.append((cand, pad_start, pad_len))
        i = j - 1
    return out


def reaches_site(text, cand, site, max_bytes=0x1000):
    """Linear disasm from cand must land exactly on site."""
    if site <= cand:
        return False
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    buf = text.bytes(cand, min(max_bytes, site - cand + 16))
    for addr, size, mn, op in md.disasm_lite(buf, cand):
        if addr == site:
            return True
        if addr > site:
            return False
        if mn == "int3":
            # a padding byte inside the candidate window breaks linear flow
            return False
    return False


def find_end(text, start, site, max_bytes=0x100000, min_pad=1):
    """Find ret/jmp-terminated end before the next padding run after site."""
    lo = text.off(max(start, site))
    hi = min(len(text.buf), lo + max_bytes)
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    i = lo
    while i < hi:
        if text.buf[i] != 0xcc:
            i += 1
            continue
        j = i
        while j < hi and text.buf[j] == 0xcc:
            j += 1
        pad_at = text.va + i
        pad_len = j - i
        end_va = text.va + j
        # linearly disassemble start..pad_at and require a terminator close to the pad
        code = text.buf[text.off(start):i]
        last_term = None
        reaches = False
        for addr, size, mn, op in md.disasm_lite(code, start):
            if addr >= pad_at:
                break
            if addr + size == pad_at:
                reaches = True
            if mn in ("ret", "retf", "jmp") or op.startswith("ret ") or op.startswith("jmp ") or mn == "ud2":
                last_term = addr + size
        if reaches and last_term is not None and 0 <= pad_at - last_term <= 0x40:
            return {"end": last_term, "pad_at": pad_at, "pad_len": pad_len,
                    "last_term": last_term, "from_ret": True}
        if reaches and pad_at - (last_term or start) > 0x40:
            # Valid code reaches padding but no nearby terminator; use padding start.
            return {"end": pad_at, "pad_at": pad_at, "pad_len": pad_len,
                    "last_term": last_term, "from_ret": False}
        i = j
    return {"end": None, "pad_at": None, "pad_len": 0, "last_term": None, "from_ret": False}


def recover(text, site, max_back=0x8000, min_pad=1, max_bytes=0x100000):
    cands = find_candidates(text, site, max_back=max_back, min_pad=min_pad)
    tried = []
    for cand, pad_start, pad_len in cands[:64]:
        ok = reaches_site(text, cand, site)
        tried.append({"cand": hex(cand), "pad_start": hex(pad_start), "pad_len": pad_len, "reaches": ok})
        if ok:
            info = find_end(text, cand, site, max_bytes=max_bytes)
            return {
                "site": hex(site),
                "start": hex(cand),
                "end": hex(info["end"]) if info["end"] else None,
                "length": info["end"] - cand if info["end"] else None,
                "pad_at": hex(info["pad_at"]) if info["pad_at"] else None,
                "pad_len": info["pad_len"],
                "from_ret": info["from_ret"],
                "tried": tried,
            }
    return {"site": hex(site), "start": None, "end": None, "length": None, "tried": tried}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("elf")
    ap.add_argument("sites", nargs="*", help="hex addresses; if omitted use hardcoded five")
    ap.add_argument("--out")
    ap.add_argument("--max-back", type=lambda x: int(x, 0), default=0x8000)
    ap.add_argument("--min-pad", type=int, default=1)
    args = ap.parse_args()
    sites = [int(x, 0) for x in args.sites] if args.sites else [
        0xc4f3402, 0xc4f4325, 0xc4f4418, 0xc4fab98, 0xc4fd712,
    ]
    text = Text(args.elf)
    results = [recover(text, s, max_back=args.max_back, min_pad=args.min_pad) for s in sites]
    payload = {"binary": args.elf, "text": [hex(text.va), hex(text.end)], "results": results}
    if args.out:
        json.dump(payload, open(args.out, "w"), indent=1)
        print(f"wrote {args.out}")
    print(json.dumps(payload, indent=1))


if __name__ == "__main__":
    main()
