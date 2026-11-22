#!/usr/bin/env python3
"""GREEN verification: locate ALL lea xrefs to a NUL-less concatenated rodata string.
Follows native-binary-recon SKILL.md: bare-byte locate + byte-prescreen + local linear
disasm from FDE starts + .eh_frame_hdr FDE lookup. detail=False everywhere.
"""
import sys, struct
from elftools.elf.elffile import ELFFile
from capstone import Cs, CS_ARCH_X86, CS_MODE_64

path = sys.argv[1]
needle = sys.argv[2].encode()

with open(path, 'rb') as f:
    elf = ELFFile(f)
    ro = elf.get_section_by_name('.rodata')
    ro_addr, ro_off, ro_data = ro['sh_addr'], ro['sh_offset'], ro.data()

    # --- Discipline #1 (skill §1): bare-byte match, NO trailing NUL ---
    pos = ro_data.find(needle)
    if pos < 0:
        sys.exit('string absent in .rodata')
    target = ro_addr + pos
    ctx = ro_data[max(0,pos-16):pos+len(needle)+32]
    print(f'STRING needle      = {needle!r}')
    print(f'STRING file offset = 0x{ro_off+pos:x}')
    print(f'STRING VA          = 0x{target:x}  (len={len(needle)})')
    print(f'STRING raw context = {ctx!r}')
    print(f'STRING terminator  = next byte after needle: {ro_data[pos+len(needle):pos+len(needle)+1]!r}')
    print()

    text = elf.get_section_by_name('.text')
    taddr, toff, tdata = text['sh_addr'], text['sh_offset'], text.data()
    tsize = len(tdata)
    print(f'.text addr=0x{taddr:x} off=0x{toff:x} size=0x{tsize:x}')

    # --- Method A: byte-prescreen (skill §2, candidate set; can have overlap phantoms) ---
    # x86-64 RIP-relative lea: REX(48/4C) 8D /r mod=00 rm=101 disp32
    # also non-REX 8D /r (32-bit) form. Encoding: [0x48|0x4c] 0x8d modrm(0x05|0x0d..) disp32
    # modrm mod=00 rm=101 => 0x05 | (reg<<3). reg=1 -> 0x0d (rcx), reg=0 -> 0x05 (rax) etc.
    disp = target  # placeholder; compute per candidate
    byte_cands = []
    for i in range(tsize - 7):
        # try REX.W forms: 48/4c 8d modrm disp32
        rex = tdata[i]
        if rex not in (0x48, 0x4c):
            continue
        if tdata[i+1] != 0x8d:
            continue
        modrm = tdata[i+2]
        if (modrm & 0xc7) != 0x05:  # mod=00, rm=101
            continue
        d = struct.unpack_from('<i', tdata, i+3)[0]
        insn_end_va = taddr + i + 7
        if insn_end_va + d == target:
            byte_cands.append((taddr + i, 7, rex))
        # also try non-REX 8D form starting at i+1 (this is the classic phantom:
        # byte-prescreen scanning every offset would also match 8d at i+1)
    # second pass: any 0x8d modrm=... rip-relative without REX, size 6
    for i in range(tsize - 6):
        if tdata[i] != 0x8d:
            continue
        modrm = tdata[i+1]
        if (modrm & 0xc7) != 0x05:
            continue
        d = struct.unpack_from('<i', tdata, i+2)[0]
        insn_end_va = taddr + i + 6
        if insn_end_va + d == target:
            byte_cands.append((taddr + i, 6, None))
    byte_cands = sorted(set(byte_cands))
    print(f'\n=== METHOD A: byte-prescreen candidates (REX.W 7B + plain 6B) ===')
    print(f'count={len(byte_cands)}')
    for va, sz, rex in byte_cands:
        print(f'  cand 0x{va:x} size={sz} rex={rex}')

    # --- Build FDE table from .eh_frame_hdr (skill §4) ---
    eh = elf.get_section_by_name('.eh_frame_hdr')
    hdr_addr, hdr_data = eh['sh_addr'], eh.data()
    version = hdr_data[0]
    eh_ptr_enc = hdr_data[1]
    fde_cnt_enc = hdr_data[2]
    lsearch_enc = hdr_data[3]
    fde_cnt = struct.unpack_from('<I', hdr_data, 8)[0]  # FIX: was offset 4 (eh_frame_ptr); count is at 8
    # portable binary-search-table parse: encoded pointers are pcrel-sdata4 in practice
    # table starts at hdr+8: [encoded eh_frame_ptr][encoded fde_count][binary search table entries]
    # For pcrel encodings we must decode relative to the VA of each field.
    def read_encoded(buf, pos, enc, field_va):
        # enc low nibble = size: 0=abs? use known DW_EH_PE encodings
        size_enc = enc & 0x0f
        base_sel = (enc >> 4) & 0x07
        sz = {0:8, 1:2, 2:4, 3:8}[size_enc] if size_enc in (0,1,2,3) else 4
        raw = int.from_bytes(buf[pos:pos+sz], 'little', signed=False)
        if base_sel == 0x3:  # pcrel
            raw = field_va + raw
        return raw, sz

    # decode fde_count with pcrel-absolute where applicable (count usually udata4 pcrel=0)
    pos = 12  # FIX: binary-search table starts at hdr+12 (4 ver/enc bytes + eh_ptr@4 + count@8)
    table_off = pos
    fdes = []  # (initial_loc_va, fde_ptr_va)
    for k in range(fde_cnt):
        il_va, s1 = read_encoded(hdr_data, pos, lsearch_enc, hdr_addr + pos); pos += s1
        fp_va, s2 = read_encoded(hdr_data, pos, lsearch_enc, hdr_addr + pos); pos += s2
        fdes.append((il_va, fp_va))
    fdes.sort()
    starts = [x[0] for x in fdes]
    import bisect
    print(f'\n.eh_frame_hdr: ver={version} eh_ptr_enc=0x{eh_ptr_enc:x} fde_cnt_enc=0x{fde_cnt_enc:x} lsearch_enc=0x{lsearch_enc:x} fde_count={fde_cnt}')

    def find_fde(addr):
        i = bisect.bisect_right(starts, addr) - 1
        if i < 0:
            return None
        return fdes[i]

    def fde_size(fde_ptr_va):
        # fde_ptr points into .eh_frame. Parse CIE pointer + augmentation to get 'size' field.
        ef = elf.get_section_by_name('.eh_frame')
        ea, eoff, edata = ef['sh_addr'], ef['sh_offset'], ef.data()
        o = fde_ptr_va - ea
        cie_ptr = struct.unpack_from('<I', edata, o)[0]
        cie_off = o - cie_ptr
        # CIE at cie_off: length(4), CIE_id(4)=0, version(1), augmentation(z...)
        cie_aug_off = cie_off + 8 + 1
        aug_end = edata.index(0, cie_aug_off)
        cie_aug = edata[cie_aug_off:aug_end].decode('ascii', 'replace')
        # FDE: length(4), CIE_pointer(4), initial_location(ptr), address_range(ptr), [aug len + data]
        # determine pointer size from CIE (assume 8 for x86-64 LP64)
        return cie_aug

    # --- Method B: local linear disassembly from each candidate's FDE start ---
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    md.detail = False  # skill §2 pitfall 3: avoid OOM
    def local_disasm(from_va, to_va):
        # from_va..to_va, read from .text bytes
        start_off = from_va - taddr
        end_off = min(to_va, taddr + tsize) - taddr
        found = []
        for insn in md.disasm(tdata[start_off:end_off], from_va):
            if insn.mnemonic != 'lea' or 'rip' not in insn.op_str:
                continue
            op = insn.op_str
            try:
                if '+' in op:
                    d = int(op.split('+')[-1].rstrip(']'), 16)
                elif '-' in op:
                    d = -int(op.split('-')[-1].rstrip(']'), 16)
                else:
                    continue
            except ValueError:
                continue
            if insn.address + insn.size + d == target:
                found.append((insn.address, insn.size, insn.mnemonic, insn.op_str))
        return found

    print(f'\n=== METHOD B: local linear disasm from FDE starts ===')
    real = []
    for cva, csz, crex in byte_cands:
        fde = find_fde(cva)
        if not fde:
            print(f'  cand 0x{cva:x}: NO FDE found')
            continue
        fstart, fptr = fde
        # disassemble from FDE start up to candidate+16 (bounded, safe)
        hits = local_disasm(fstart, cva + 32)
        # pick hit equal to candidate (true insn boundary) if any
        exact = [h for h in hits if h[0] == cva]
        status = 'REAL' if exact else 'PHANTOM (byte-prescreen only, not on insn boundary)'
        print(f'  cand 0x{cva:x} (size={csz}): FDE start=0x{fstart:x} fde_ptr=0x{fptr:x} -> {status}')
        if hits:
            for h in hits:
                print(f'      disasm hit: 0x{h[0]:x} size={h[1]} {h[2]} {h[3]}')
        if exact:
            real.append((exact[0][0], exact[0][1], fstart))  # FIX: exact[0] is the hit tuple

    real = sorted(set(real))
    print(f'\n=== RESULT ===')
    print(f'REAL lea sites count={len(real)}')
    for va, sz, fstart in real:
        print(f'  lea @ 0x{va:x} size={sz}  FDE start=0x{fstart:x}')
