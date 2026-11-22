#!/usr/bin/env python3
"""Resolve ELF dynamic relocations and raw data for given virtual addresses."""
import sys
from elftools.elf.elffile import ELFFile

def main():
    path = sys.argv[1]
    vas = [int(x, 0) for x in sys.argv[2:]]
    with open(path, "rb") as f:
        elf = ELFFile(f)
        secs = [(s["sh_addr"], s["sh_addr"] + s["sh_size"], s["sh_offset"], s.name)
                for s in elf.iter_sections() if s["sh_type"] != "SHT_NOBITS" and s["sh_size"]]
        relocs = {}
        for s in elf.iter_sections():
            if s["sh_type"] not in ("SHT_RELA", "SHT_REL"):
                continue
            for r in s.iter_relocations():
                target = r["r_offset"]
                if target not in vas:
                    continue
                addend = None
                if s["sh_type"] == "SHT_RELA":
                    addend = r["r_addend"]
                sym = None
                if r["r_info_sym"]:
                    try:
                        symtab = elf.get_section(s["r_info_sym"])
                    except Exception:
                        symtab = None
                    if symtab is None:
                        # locate symtab linked from this relocation section
                        link = elf.get_section(s["sh_link"])
                        sym = link.get_symbol(r["r_info_sym"]).name
                relocs[target] = (s.name, r["r_info_type"], sym, addend)
        f.seek(0)
        data = f.read()
        for va in vas:
            off = None
            sname = "?"
            for lo, hi, fo, nm in secs:
                if lo <= va < hi:
                    off = fo + (va - lo)
                    sname = nm
                    break
            raw = data[off:off+32].hex() if off is not None else ""
            r = relocs.get(va)
            print(f"{va:#x} sec={sname} off={off:#x}" if off is not None else f"{va:#x} UNMAPPED")
            print(f"  raw32={raw}")
            print(f"  reloc={r}")

if __name__ == "__main__":
    main()
