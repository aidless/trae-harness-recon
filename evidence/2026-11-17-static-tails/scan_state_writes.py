#!/usr/bin/env python3
"""Lightweight x86-64 text scan for libharness gate state writes.

Uses capstone disasm_lite (no detail objects) to stay within memory limits.
"""
import json
import re
import sys
from collections import deque

from capstone import Cs, CS_ARCH_X86, CS_MODE_64

BIN = "<TRAE_APP>/ai-agent/libharness.so"
TEXT_VA = 0x3e59000
TEXT_END = 0xdb093bc
TEXT_OFF = 0x3e58000
GOT_PTR = 0xe172a70
TABLE_LO, TABLE_HI = 0xe191000, 0xe192000
REG_RE = re.compile(r"^([a-z0-9]+)")
RIP_RE = re.compile(r"\[rip\s*([+-])\s*(0x[0-9a-f]+)\]")
MEM_REG_RE = re.compile(r"\[([a-z0-9]+)(?:\s*([+-])\s*(0x[0-9a-f]+))?\]")
STORE_MNEMONICS = {"mov", "movabs", "movzx", "movsx", "lea", "xchg", "add", "sub", "and", "or", "xor", "inc", "dec", "shl", "shr", "sar", "rol", "ror", "neg", "not", "adc", "sbb", "bt", "bts", "btr", "btc", "cmp", "test"}


def rip_target(addr, size, op_str):
    m = RIP_RE.search(op_str)
    if not m:
        return None
    d = int(m.group(2), 16)
    return addr + size + (d if m.group(1) == "+" else -d)


def parse_reg(op_str):
    m = REG_RE.match(op_str.strip())
    return m.group(1) if m else None


def mem_via(op_str, reg):
    for m in MEM_REG_RE.finditer(op_str):
        if m.group(1) == reg:
            disp = 0
            if m.group(2):
                d = int(m.group(3), 16)
                disp = d if m.group(2) == "+" else -d
            return disp
    return None


def main():
    out_path = sys.argv[1] if len(sys.argv) > 1 else "state-write-scan.json"
    data = open(BIN, "rb").read()[TEXT_OFF:TEXT_OFF + (TEXT_END - TEXT_VA)]
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    hits = []
    prev = deque(maxlen=6)
    gotreg = {}
    count = 0

    def record(kind, addr, size, mn, op, extra=None):
        rec = {
            "kind": kind,
            "addr": hex(addr),
            "size": size,
            "insn": f"{mn} {op}",
            "prev": [f"{i[0]:#x}: {i[2]} {i[3]}" for i in prev],
        }
        if extra:
            rec.update(extra)
        hits.append(rec)

    for addr, size, mn, op in md.disasm_lite(data, TEXT_VA):
        count += 1
        rt = rip_target(addr, size, op)
        in_table = rt is not None and TABLE_LO <= rt < TABLE_HI
        hit_got = rt == GOT_PTR
        imm_hit = any(x in op for x in ("0xe191600", "0xe191610", "0xe172a70", "236525056"))
        if in_table or hit_got or imm_hit:
            record("rip_or_imm_ref", addr, size, mn, op, {"rip_target": hex(rt) if rt is not None else None})

        # Register holding pointer read from GOT slot.
        if hit_got:
            parts = [p.strip() for p in op.split(",")]
            if len(parts) >= 2 and "ptr [rip" in parts[-1]:
                reg = parse_reg(parts[0])
                if reg:
                    if reg in gotreg:
                        record("got_pointer_reload", addr, size, mn, op, {"dst_reg": reg})
                    gotreg[reg] = GOT_PTR
                    record("got_pointer_load", addr, size, mn, op, {"dst_reg": reg})

        # Any memory reference through a tracked GOT pointer register.
        for reg in list(gotreg):
            disp = mem_via(op, reg)
            if disp is not None and (disp == 0x10 or 0 <= disp <= 0x20):
                first = parse_reg(op.split(",")[0])
                direction = "write" if first == reg else "read_or_other"
                record("mem_via_got_pointer", addr, size, mn, op, {
                    "base_reg": reg,
                    "disp": hex(disp),
                    "direction_heuristic": direction,
                    "got_slot": hex(gotreg[reg]),
                })

        # Conservative register invalidation: if a tracked register is written,
        # drop it unless this instruction was the GOT load handled above.
        parts = [p.strip() for p in op.split(",")]
        if parts:
            dst = parse_reg(parts[0])
            if dst in gotreg and not (hit_got and "ptr [rip" in parts[-1]):
                gotreg.pop(dst, None)

        prev.append((addr, size, mn, op))

    result = {
        "binary": BIN,
        "text": [hex(TEXT_VA), hex(TEXT_END)],
        "instructions": count,
        "targets": {
            "got_pointer": hex(GOT_PTR),
            "table_range": [hex(TABLE_LO), hex(TABLE_HI)],
            "state_offset": "0x10",
            "stride": "0x18",
        },
        "hits": hits,
    }
    with open(out_path, "w") as f:
        json.dump(result, f, indent=2)
    print(json.dumps({k: v for k, v in result.items() if k != "hits"}, indent=2))
    print("hits", len(hits), "->", out_path)


if __name__ == "__main__":
    main()
