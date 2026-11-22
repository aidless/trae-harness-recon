#!/tmp/elfenv/bin/python
"""Map function start addresses / arbitrary VAs to ELF symbols and dump rodata strings.
Usage:
  elfhelp.py <binary> syms                      -> dump all FUNC symbols (addr, size, name)
  elfhelp.py <binary> sym <addr> [<addr>...]    -> nearest containing symbol for each VA
  elfhelp.py <binary> str <addr> [<addr>...]    -> null/bounded C string(s) at rodata VAs
  elfhelp.py <binary> grep <substr>             -> FUNC symbols whose name contains substr
"""
import sys
from elftools.elf.elffile import ELFFile

path = sys.argv[1]
mode = sys.argv[2] if len(sys.argv) > 2 else 'syms'

f = open(path, 'rb')
elf = ELFFile(f)

# collect symbols
syms = []  # (addr, size, name, type, bind)
for sec in elf.iter_sections():
    if sec.header['sh_type'] in ('SHT_SYMTAB', 'SHT_DYNSYM'):
        try:
            symtab = sec
        except Exception:
            continue
        for i, sym in enumerate(symtab.iter_symbols()):
            addr = sym['st_value']
            size = sym['st_size']
            name = sym.name
            info = sym['st_info']
            typ = info['type']
            bind = info['bind']
            if addr and typ in ('STT_FUNC',):
                syms.append((addr, size, name, typ, bind))
# dedupe by addr keep named
byaddr = {}
for a, s, n, t, b in syms:
    if a not in byaddr or (n and not byaddr[a][2]):
        byaddr[a] = (a, s, n, t, b)
syms = sorted(byaddr.values())

def nearest(va):
    best = None
    for a, s, n, t, b in syms:
        if a <= va:
            if s and va < a + s:
                return (a, s, n, 'inside')
            if best is None or a > best[0]:
                best = (a, s, n, 'after')
        else:
            break
    return best

# section data map for string reads
def read_str(va, maxlen=400):
    for sec in elf.iter_sections():
        addr = sec['sh_addr']
        if addr == 0:
            continue
        size = sec['sh_size']
        if addr <= va < addr + size:
            off = sec['sh_offset'] + (va - addr)
            f.seek(off)
            data = f.read(min(maxlen, addr + size - va))
            end = data.find(b'\x00')
            if end >= 0:
                data = data[:end]
            return sec.name, data.decode('utf-8', 'replace')
    return None, None

if mode == 'syms':
    for a, s, n, t, b in syms:
        print(f"0x{a:x}\t0x{s:x}\t{b}\t{n}")
elif mode == 'sym':
    for arg in sys.argv[3:]:
        va = int(arg, 16)
        r = nearest(va)
        if r:
            print(f"{arg} -> 0x{r[0]:x} +0x{va-r[0]:x} size=0x{r[1]:x} [{r[3]}] {r[2]}")
        else:
            print(f"{arg} -> NO SYMBOL")
elif mode == 'str':
    for arg in sys.argv[3:]:
        va = int(arg, 16)
        sec, s = read_str(va)
        print(f"{arg} [{sec}]: {s!r}")
elif mode == 'grep':
    sub = sys.argv[3].lower()
    for a, s, n, t, b in syms:
        if sub in n.lower():
            print(f"0x{a:x}\t0x{s:x}\t{b}\t{n}")
f.close()
