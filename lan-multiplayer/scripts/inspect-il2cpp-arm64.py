"""Disassemble a small ARM64 IL2CPP RVA range from an Android ELF.

This is a read-only reverse-engineering helper. Addresses accepted on the
command line are RVAs as printed by Il2CppDumper (for example, 0x3397400).
"""

from __future__ import annotations

import argparse
import struct
from pathlib import Path

from capstone import CS_ARCH_ARM64, CS_MODE_ARM, Cs
from capstone.arm64 import ARM64_OP_IMM, ARM64_OP_MEM
from elftools.elf.elffile import ELFFile


def rva_to_file_offset(elf: ELFFile, rva: int) -> int:
    for segment in elf.iter_segments():
        if segment["p_type"] != "PT_LOAD":
            continue
        start = int(segment["p_vaddr"])
        end = start + int(segment["p_filesz"])
        if start <= rva < end:
            return int(segment["p_offset"]) + (rva - start)
    raise ValueError(f"RVA 0x{rva:x} is outside the ELF load segments")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("elf", type=Path)
    parser.add_argument("rva", type=lambda value: int(value, 0), nargs="+")
    parser.add_argument("--bytes", type=lambda value: int(value, 0), default=0x100)
    parser.add_argument(
        "--xrefs",
        action="store_true",
        help="scan executable segments for direct branch references to each RVA",
    )
    parser.add_argument(
        "--data-xrefs",
        action="store_true",
        help="scan ADRP/LDR pairs that load one of the supplied data RVAs",
    )
    args = parser.parse_args()

    disassembler = Cs(CS_ARCH_ARM64, CS_MODE_ARM)
    with args.elf.open("rb") as stream:
        elf = ELFFile(stream)
        if args.xrefs:
            targets = set(args.rva)
            references: dict[int, list[int]] = {target: [] for target in targets}
            for segment in elf.iter_segments():
                if segment["p_type"] != "PT_LOAD" or not int(segment["p_flags"]) & 1:
                    continue
                start = int(segment["p_vaddr"])
                code = segment.data()
                # Scan fixed-width branch encodings: linear disassembly can stop
                # at embedded data/unsupported instructions before a real caller.
                for offset in range(0, len(code) - 3, 4):
                    word = struct.unpack_from("<I", code, offset)[0]
                    if word & 0x7C000000 != 0x14000000:
                        continue
                    immediate = word & 0x03FFFFFF
                    if immediate & 0x02000000:
                        immediate -= 0x04000000
                    address = start + offset
                    target = address + immediate * 4
                    if target in references:
                        references[target].append(address)
            for target in args.rva:
                callers = ", ".join(f"0x{caller:X}" for caller in references[target])
                print(f"XREF 0x{target:X}: {callers or '(none)'}")

        if args.data_xrefs:
            targets = set(args.rva)
            references: dict[int, list[int]] = {target: [] for target in targets}
            for segment in elf.iter_segments():
                if segment["p_type"] != "PT_LOAD" or not int(segment["p_flags"]) & 1:
                    continue
                start = int(segment["p_vaddr"])
                code = segment.data()
                recent_pages: dict[int, tuple[int, int]] = {}
                for offset in range(0, len(code) - 3, 4):
                    address = start + offset
                    word = struct.unpack_from("<I", code, offset)[0]
                    recent_pages = {
                        register: (page, remaining - 1)
                        for register, (page, remaining) in recent_pages.items()
                        if remaining > 1
                    }

                    # ADRP Xd, page: decode fixed-width ARM64 directly. Linear
                    # Capstone iteration can stop at literal pools embedded in
                    # executable IL2CPP segments and silently miss later code.
                    if word & 0x9F000000 == 0x90000000:
                        destination = word & 0x1F
                        immediate = (((word >> 5) & 0x7FFFF) << 2) | (
                            (word >> 29) & 0x3
                        )
                        if immediate & (1 << 20):
                            immediate -= 1 << 21
                        page = (address & ~0xFFF) + (immediate << 12)
                        recent_pages[destination] = (page, 8)
                        continue

                    target = None
                    # ADD Xd, Xn, #imm12{, LSL #12}
                    if word & 0xFF000000 == 0x91000000:
                        base = (word >> 5) & 0x1F
                        if base in recent_pages:
                            immediate = (word >> 10) & 0xFFF
                            if word & (1 << 22):
                                immediate <<= 12
                            target = recent_pages[base][0] + immediate
                    # LDR Xt, [Xn, #imm12*8]
                    elif word & 0xFFC00000 == 0xF9400000:
                        base = (word >> 5) & 0x1F
                        if base in recent_pages:
                            target = recent_pages[base][0] + (
                                ((word >> 10) & 0xFFF) * 8
                            )

                    if target in references:
                        references[target].append(address)
            for target in args.rva:
                callers = ", ".join(f"0x{caller:X}" for caller in references[target])
                print(f"DATA XREF 0x{target:X}: {callers or '(none)'}")

        for rva in args.rva:
            offset = rva_to_file_offset(elf, rva)
            stream.seek(offset)
            code = stream.read(args.bytes)
            print(f"\nRVA 0x{rva:X} (file offset 0x{offset:X})")
            for instruction in disassembler.disasm(code, rva):
                print(
                    f"0x{instruction.address:08X}: "
                    f"{instruction.mnemonic:<8} {instruction.op_str}"
                )


if __name__ == "__main__":
    main()
