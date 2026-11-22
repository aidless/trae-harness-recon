#!/usr/bin/env python3
"""Dump printable C strings near a virtual address in an ELF."""
import sys
from elftools.elf.elffile import ELFFile

def load(path):
    f = open(path, "rb")
    elf = ELFFile(f)
    f.seek(0)
    secs = []
    for s in elf.iter_sections():
        if s["sh_type"] == "SHT_NOBITS":
            continue
        va = s["sh_addr"]
        sz = s["sh_size"]
        if sz == 0:
            continue
        secs.append((va, va + sz, s["sh_offset"], s.name))
    return f, secs

def va_to_off(secs, va):
    for lo, hi, off, name in secs:
        if lo <= va < hi:
            return off + (va - lo), name
    return None, None

def cstr_at(data, off, maxlen=256):
    chunk = data[off:off+maxlen]
    end = chunk.find(b"\0")
    if end < 0:
        end = len(chunk)
    s = chunk[:end]
    if not s or any(b < 32 or b > 126 for b in s):
        return None
    return s.decode("ascii", "replace")

def main():
    path, va_s, radius_s = sys.argv[1], int(sys.argv[2], 0), int(sys.argv[3], 0)
    f, secs = load(path)
    data = f.read()
    start = va_s - radius_s
    end = va_s + radius_s
    off, name = va_to_off(secs, start)
    if off is None:
        print("start VA not mapped")
        return
    off_end, name2 = va_to_off(secs, end)
    if off_end is None:
        off_end = len(data)
    blob = data[off:off_end]
    hits = []
    for i, b in enumerate(blob):
        if b == 0:
            continue
        s = cstr_at(data, off + i)
        if s and len(s) >= 3:
            hits.append((start + i, s))
    for va, s in hits:
        if len(s) > 180:
            s = s[:180] + "..."
        mark = " <== target" if va <= va_s < va + len(s) + 1 else ""
        print(f"{va:#x} [{name}] {s!r}{mark}")

if __name__ == "__main__":
    main()
