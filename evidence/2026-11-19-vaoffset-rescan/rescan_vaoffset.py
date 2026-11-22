#!/usr/bin/env python3
"""系统性假阴性普查：对关键串用 target 集合 {VA, VA-1, VA-2} 重扫 lea，
看是否有旧结论因'只匹配串首 VA'而漏站点。只做字节预筛，报候选数对比。"""
import struct,sys
from elftools.elf.elffile import ELFFile
P=sys.argv[1]
STRINGS=sys.argv[2:]
with open(P,'rb') as f:
    elf=ELFFile(f)
    ro=elf.get_section_by_name('.rodata'); ra,ro_off,rd=ro['sh_addr'],ro['sh_offset'],ro.data()
    tx=elf.get_section_by_name('.text'); ta,toff,td=tx['sh_addr'],tx['sh_offset'],tx.data()
    # 预建所有 lea disp -> 目标 VA 的索引（一次扫 .text，多次查询）
    from collections import defaultdict
    tgt2sites=defaultdict(list)
    for i in range(len(td)-7):
        if td[i] in (0x48,0x4c) and td[i+1]==0x8d and (td[i+2]&0xc7)==0x05:
            d=struct.unpack_from('<i',td,i+3)[0]
            tgt2sites[ta+i+7+d].append((ta+i,7,'rex'))
        if td[i]==0x8d and (td[i+1]&0xc7)==0x05:
            d=struct.unpack_from('<i',td,i+2)[0]
            tgt2sites[ta+i+6+d].append((ta+i,6,'raw'))
    print(f'binary={P}  .text={len(td):#x}B  indexed_targets={len(tgt2sites)}')
    for s in STRINGS:
        needle=s.encode(); pos=rd.find(needle)
        if pos<0: print(f'  [{s}] ABSENT'); continue
        va=ra+pos; term=rd[pos+len(needle):pos+len(needle)+1]
        parts=[]
        for delta in (0,-1,-2):
            sites=tgt2sites.get(va+delta,[])
            parts.append(f'VA{delta:+d}(0x{va+delta:x})={len(sites)}'+(':'+','.join(f'0x{a:x}' for a,_,_ in sites[:4]) if sites else ''))
        print(f'  [{s}] va=0x{va:x} term={term!r}')
        for p in parts: print(f'      {p}')
