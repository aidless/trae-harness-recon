#!/tmp/elfenv/bin/python
"""Annotated disassembly: resolve rip-relative LEA/refs to rodata strings and call targets to symbols.
Usage: disasm.py <binary> <start_hex> <size_hex> [--max N]
"""
import sys
from elftools.elf.elffile import ELFFile
from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86 import X86_OP_MEM, X86_OP_IMM, X86_OP_REG

path = sys.argv[1]
start = int(sys.argv[2], 16)
size = int(sys.argv[3], 16)
maxins = 10**9
if '--max' in sys.argv:
    maxins = int(sys.argv[sys.argv.index('--max') + 1])

f = open(path, 'rb')
elf = ELFFile(f)

# symtab map
syms = []
for sec in elf.iter_sections():
    if sec.header['sh_type'] in ('SHT_SYMTAB', 'SHT_DYNSYM'):
        for sym in sec.iter_symbols():
            a = sym['st_value']
            if a and sym['st_info']['type'] == 'STT_FUNC' and sym.name:
                syms.append((a, sym.name))
syms.sort()
def symname(va):
    best = None
    for a, n in syms:
        if a <= va:
            best = n
        else:
            break
    return best

# section map for reads
secs = []
for sec in elf.iter_sections():
    addr = sec['sh_addr']
    if addr:
        secs.append((addr, sec['sh_size'], sec['sh_offset'], sec.name))
secs.sort()

def read_bytes(va, n=300):
    for a, s, off, name in secs:
        if a <= va < a + s:
            f.seek(off + (va - a))
            return f.read(min(n, a + s - va)), name
    return b'', None

def cstr(va):
    d, sec = read_bytes(va, 300)
    if not d:
        return None
    # skip if starts with non-printable
    end = d.find(b'\x00')
    raw = d[:end] if end >= 0 else d[:80]
    if not raw:
        return None
    txt = raw.decode('utf-8', 'replace')
    printable = sum(1 for c in txt if c.isprintable())
    if printable / max(1, len(txt)) < 0.7:
        return None
    return txt

# get code bytes
code, _ = read_bytes(start, size)
md = Cs(CS_ARCH_X86, CS_MODE_64)
md.detail = True

count = 0
for ins in md.disasm(code, start):
    if count >= maxins:
        print(f"... (truncated at {maxins} insns)")
        break
    count += 1
    comment = ''
    # rip-relative memory operand
    for op in ins.operands:
        if op.type == X86_OP_MEM and op.mem.base == X86_OP_REG and ins.reg_name(op.mem.base) == 'rip':
            target = ins.address + ins.size + op.mem.disp
            s = cstr(target)
            if s:
                # show a bounded slice for long concatenated blobs
                shown = s[:110]
                comment += f' ; ->0x{target:x} "{shown}"'
            else:
                comment += f' ; ->0x{target:x}'
    # call/jmp immediate target
    if ins.mnemonic in ('call', 'jmp') and ins.operands and ins.operands[0].type == X86_OP_IMM:
        t = ins.operands[0].imm
        nm = symname(t)
        if nm:
            comment += f' ; {nm}'
    print(f"0x{ins.address:x}:\t{ins.mnemonic:<8}{ins.op_str:<45}{comment}")
f.close()
