#!/usr/bin/env python3
"""Targeted full-text scan for selected RIP references and byte-store patterns."""
import json
import re
import sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_64

BIN = "<TRAE_APP>/ai-agent/libharness.so"
TEXT_VA = 0x3e59000
TEXT_END = 0xdb093bc
TEXT_OFF = 0x3e58000
TARGETS = {
    0xe1f47a0: "global_mode",
    0xe1c7100: "alt_object_slot",
    0xe1c7108: "alt_vtable_slot",
    0xe17bf98: "registry_head",
    0xe17bfa0: "registry_key",
    0xe17bfb0: "registry_mode_a",
    0xe17bfb8: "registry_mode_b",
    0xe17bfc0: "registry_vtable",
    0xe157700: "noop_vtable",
    0x2ae9ffa: "rwlock_panic_string",
    0xe15c958: "ensure_state_got",
}
RIP_RE = re.compile(r"\[rip\s*([+-])\s*(0x[0-9a-f]+)\]")
WRITE3_RE = re.compile(r"(?:mov|xchg|cmpxchg|add|sub|or|and|xor)\s+byte ptr \[[^\]]+\+0x10\], (?:3|0x3)(?:,|\s|$)")
CALL_ENSURE_RE = re.compile(r"^call\s+0xda31040$")

def rip_target(addr, size, op):
    m = RIP_RE.search(op)
    if not m:
        return None
    d = int(m.group(2), 16)
    return addr + size + (d if m.group(1) == "+" else -d)

def main():
    out_path = sys.argv[1] if len(sys.argv) > 1 else "targeted-scan.json"
    data = open(BIN, "rb").read()[TEXT_OFF:TEXT_OFF + (TEXT_END - TEXT_VA)]
    md = Cs(CS_ARCH_X86, CS_MODE_64)
    hits = []
    count = 0
    for addr, size, mn, op in md.disasm_lite(data, TEXT_VA):
        count += 1
        rt = rip_target(addr, size, op)
        insn = f"{mn} {op}"
        if rt in TARGETS:
            hits.append({"kind": "rip_ref", "target": hex(rt), "name": TARGETS[rt], "addr": hex(addr), "insn": insn, "size": size})
        if WRITE3_RE.search(insn):
            hits.append({"kind": "byte_write_3_at_0x10", "addr": hex(addr), "insn": insn, "size": size})
        if CALL_ENSURE_RE.match(insn):
            hits.append({"kind": "direct_call_ensure", "addr": hex(addr), "insn": insn, "size": size})
    json.dump({"binary": BIN, "instructions": count, "hits": hits}, open(out_path, "w"), indent=1)
    print(f"instructions={count} hits={len(hits)} out={out_path}")
    for h in hits:
        print(h)

if __name__ == "__main__":
    main()
