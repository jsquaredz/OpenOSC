#!/usr/bin/env python3
"""Disassemble part of a firmware image as Thumb-2, or find the code that loads a constant.

    disassemble.py IMAGE ADDRESS [--count N]     list N instructions from ADDRESS
    disassemble.py IMAGE --refs VALUE            list literal-pool words equal to VALUE and the
                                                 LDR instructions that load them

PC-relative loads are annotated with the literal they load. Requires `capstone` (see
requirements.txt).
"""
import argparse
from pathlib import Path
import struct

from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB, CS_MODE_MCLASS


def literal_address(instruction):
    """Address a PC-relative LDR reads from, or None."""
    if not instruction.mnemonic.startswith("ldr") or "[pc" not in instruction.op_str:
        return None
    try:
        offset = int(instruction.op_str.split("#")[-1].rstrip("]"), 0)
    except ValueError:
        return None
    return ((instruction.address + 4) & ~3) + offset


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image", type=Path)
    parser.add_argument("address", nargs="?", type=lambda text: int(text, 16), help="start address (hex)")
    parser.add_argument("--count", type=int, default=40, help="instructions to list (default: 40)")
    parser.add_argument("--refs", type=lambda text: int(text, 16), help="constant to look for (hex)")
    parser.add_argument("--base", type=lambda text: int(text, 0), default=0x08001000,
                        help="load address of the image (default: 0x08001000)")
    args = parser.parse_args()

    image = args.image.read_bytes()
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)

    def word_at(address):
        offset = address - args.base
        return struct.unpack_from("<I", image, offset)[0] if 0 <= offset <= len(image) - 4 else None

    if args.refs is not None:
        for offset in range(0, len(image) - 3, 4):
            if struct.unpack_from("<I", image, offset)[0] != args.refs:
                continue
            literal = args.base + offset
            loaders = []
            for start in range(max(0, offset - 4096), offset, 2):
                for instruction in md.disasm(image[start:start + 4], args.base + start, 1):
                    if literal_address(instruction) == literal:
                        loaders.append("%08x" % instruction.address)
            print("literal at %08x, loaded at: %s" % (literal, " ".join(loaders) or "-"))
        return

    if args.address is None:
        parser.error("give an address or --refs")
    offset = (args.address & ~1) - args.base
    if not 0 <= offset < len(image):
        parser.error("address outside the image")
    for count, instruction in enumerate(md.disasm(image[offset:], args.address & ~1)):
        if count >= args.count:
            break
        note = ""
        literal = literal_address(instruction)
        if literal is not None and word_at(literal) is not None:
            note = "  ; =0x%08x" % word_at(literal)
        print("%08x: %-8s %s%s" % (instruction.address, instruction.mnemonic, instruction.op_str, note))


if __name__ == "__main__":
    main()
