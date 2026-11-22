#!/usr/bin/env python3
"""Find RIP-relative code references to BB_IPC_/BP_IPC_ strings in an ELF."""
import argparse
import json
import re
import struct
from elftools.elf.elffile import ELFFile

PAT = re.compile(rb"[\x48-\x4f][\x8d\x8b][\x05\x0d\x15\x1d\x25\x2d\x35\x3d]")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("elf")
    ap.add_argument("--out", required=True)
    args = ap.parse_args()
    with open(args.elf, "rb") as f:
        e = ELFFile(f)
        f.seek(0)
        data = f.read()
        text = e.get_section_by_name(".text")
        ro = e.get_section_by_name(".rodata")
        tva, toff, tsz = text["sh_addr"], text["sh_offset"], text["sh_size"]
        rva, roff, rsz = ro["sh_addr"], ro["sh_offset"], ro["sh_size"]
        tbuf = data[toff:toff + tsz]
        rbuf = data[roff:roff + rsz]
        strings = {}
        for pat in (b"BB_IPC_", b"BP_IPC_"):
            pos = 0
            while True:
                i = rbuf.find(pat, pos)
                if i < 0:
                    break
                strings[rva + i] = pat.decode()
                pos = i + 1
        hits = []
        for m in PAT.finditer(tbuf):
            i = m.start()
            disp = struct.unpack_from("<i", tbuf, i + 3)[0]
            va = tva + i
            target = va + 7 + disp
            if target in strings:
                hits.append({
                    "ref_addr": hex(va),
                    "target": hex(target),
                    "prefix": strings[target],
                    "bytes": tbuf[i:i + 7].hex(),
                    "op": "lea" if tbuf[i + 1] == 0x8d else "mov",
                })
    json.dump({"elf": args.elf, "strings": {hex(k): v for k, v in strings.items()},
               "refs": hits}, open(args.out, "w"), indent=1)
    print(f"strings={len(strings)} refs={len(hits)} out={args.out}")
    for h in hits:
        print(h)


if __name__ == "__main__":
    main()
