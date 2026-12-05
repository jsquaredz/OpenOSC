#!/usr/bin/env python3
"""Write an annotated Thumb-2 listing of the ZT702S stock application, one function at a time.

Functions are found by recursive descent from the vector table, every BL target and every address in
the names file, so data (fonts, images, tables) is not decoded as code. Each instruction is
annotated with what the tool can tell about it:

- PC-relative loads show the literal they load, named when it is a peripheral register, a function,
  a string or a RAM variable;
- loads and stores through a base register that holds a known constant show the register they reach,
  for example `GPIOE.IDT` for `ldr r0, [r1, #8]` after `ldr r1, =0x40011800`;
- calls and branches show the target's name.

Register tracking is a straight-line approximation within each function and can be wrong after a
branch target. Treat the annotations as hints, and check anything important against the
instructions.

Names come from names.txt beside this script (address, name, optional comment). Unnamed functions
are called sub_<address>.

Requires `capstone` (see requirements.txt).
"""
import argparse
from pathlib import Path
import re
import struct

from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB, CS_MODE_MCLASS
from capstone.arm import (ARM_CC_AL, ARM_CC_INVALID, ARM_OP_IMM, ARM_OP_MEM, ARM_OP_REG, ARM_REG_PC, ARM_REG_R4,
                         ARM_REG_R5, ARM_REG_R6, ARM_REG_R7, ARM_REG_R8, ARM_REG_R9, ARM_REG_R10, ARM_REG_R11)

CALLEE_SAVED = (ARM_REG_R4, ARM_REG_R5, ARM_REG_R6, ARM_REG_R7, ARM_REG_R8, ARM_REG_R9, ARM_REG_R10, ARM_REG_R11)

GPIO = {0x00: "CFGLR", 0x04: "CFGHR", 0x08: "IDT", 0x0C: "ODT", 0x10: "SCR", 0x14: "CLR", 0x18: "WPR"}
TMR = {0x00: "CTRL1", 0x04: "CTRL2", 0x08: "STCTRL", 0x0C: "IDEN", 0x10: "ISTS", 0x14: "SWEVT", 0x18: "CM1",
       0x1C: "CM2", 0x20: "CCTRL", 0x24: "CVAL", 0x28: "DIV", 0x2C: "PR", 0x30: "RPR", 0x34: "C1DT",
       0x38: "C2DT", 0x3C: "C3DT", 0x40: "C4DT", 0x44: "BRK", 0x48: "DMACTRL", 0x4C: "DMADT"}
USART = {0x00: "STS", 0x04: "DT", 0x08: "BAUDR", 0x0C: "CTRL1", 0x10: "CTRL2", 0x14: "CTRL3", 0x18: "GDIV"}
SPI = {0x00: "CTRL1", 0x04: "CTRL2", 0x08: "STS", 0x0C: "DT", 0x10: "CPOLY", 0x14: "RCRC", 0x18: "TCRC",
       0x1C: "I2SCTRL", 0x20: "I2SCLK"}
ADC = {0x00: "STS", 0x04: "CTRL1", 0x08: "CTRL2", 0x0C: "SPT1", 0x10: "SPT2", 0x14: "PCDTO1", 0x18: "PCDTO2",
       0x1C: "PCDTO3", 0x20: "PCDTO4", 0x24: "VMHB", 0x28: "VMLB", 0x2C: "OSQ1", 0x30: "OSQ2", 0x34: "OSQ3",
       0x38: "PSQ", 0x3C: "PDT1", 0x40: "PDT2", 0x44: "PDT3", 0x48: "PDT4", 0x4C: "ODT"}
DMA = {0x00: "STS", 0x04: "CLR", 0xA0: "SRC_SEL0", 0xA4: "SRC_SEL1"}
for channel in range(1, 8):
    for offset, name in enumerate(("CTRL", "DTCNT", "PADDR", "MADDR")):
        DMA[0x08 + 20 * (channel - 1) + 4 * offset] = "C%d%s" % (channel, name)
PERIPHERALS = [
    (0x40000000, "TMR2", TMR), (0x40000400, "TMR3", TMR), (0x40000800, "TMR4", TMR),
    (0x40000C00, "TMR5", TMR), (0x40001000, "TMR6", TMR), (0x40001400, "TMR7", TMR),
    (0x40001800, "TMR12", TMR), (0x40001C00, "TMR13", TMR), (0x40002000, "TMR14", TMR),
    (0x40002800, "ERTC", {}), (0x40002C00, "WWDT", {}),
    (0x40003000, "WDT", {0x00: "CMD", 0x04: "DIV", 0x08: "RLD", 0x0C: "STS"}),
    (0x40003800, "SPI2", SPI), (0x40003C00, "SPI3", SPI), (0x40004400, "USART2", USART),
    (0x40004800, "USART3", USART), (0x40004C00, "UART4", USART), (0x40005000, "UART5", USART),
    (0x40005400, "I2C1", {}), (0x40005800, "I2C2", {}), (0x40005C00, "USBFS", {}), (0x40006400, "CAN1", {}),
    (0x40006C00, "BPR", {}), (0x40007000, "PWR", {0x00: "CTRL", 0x04: "CTRLSTS"}),
    (0x40007400, "DAC", {0x00: "CTRL", 0x04: "SWTRG", 0x08: "D1DTH12R", 0x0C: "D1DTH12L", 0x10: "D1DTH8R",
                         0x14: "D2DTH12R", 0x18: "D2DTH12L", 0x1C: "D2DTH8R", 0x2C: "D1ODT", 0x30: "D2ODT"}),
    (0x40010000, "IOMUX", {0x00: "EVTOUT", 0x04: "REMAP", 0x08: "EXINTC1", 0x0C: "EXINTC2", 0x10: "EXINTC3",
                           0x14: "EXINTC4", 0x1C: "REMAP2"}),
    (0x40010400, "EXINT", {0x00: "INTEN", 0x04: "EVTEN", 0x08: "POLCFG1", 0x0C: "POLCFG2", 0x10: "SWTRG",
                           0x14: "INTSTS"}),
    (0x40010800, "GPIOA", GPIO), (0x40010C00, "GPIOB", GPIO), (0x40011000, "GPIOC", GPIO),
    (0x40011400, "GPIOD", GPIO), (0x40011800, "GPIOE", GPIO),
    (0x40012400, "ADC1", ADC), (0x40012800, "ADC2", ADC), (0x40012C00, "TMR1", TMR), (0x40013000, "SPI1", SPI),
    (0x40013400, "TMR8", TMR), (0x40013800, "USART1", USART), (0x40013C00, "ADC3", ADC),
    (0x40014C00, "TMR9", TMR), (0x40015000, "TMR10", TMR), (0x40015400, "TMR11", TMR),
    (0x40020000, "DMA1", DMA), (0x40020400, "DMA2", DMA),
    (0x40021000, "CRM", {0x00: "CTRL", 0x04: "CFG", 0x08: "CLKINT", 0x0C: "APB2RST", 0x10: "APB1RST",
                         0x14: "AHBEN", 0x18: "APB2EN", 0x1C: "APB1EN", 0x20: "BPDC", 0x24: "CTRLSTS",
                         0x28: "AHBRST", 0x30: "MISC1", 0x54: "MISC3"}),
    (0x40022000, "FLASH", {0x00: "PSR", 0x04: "UNLOCK", 0x08: "USD_UNLOCK", 0x0C: "STS", 0x10: "CTRL",
                           0x14: "ADDR", 0x1C: "USD", 0x20: "EPPS", 0x44: "UNLOCK2", 0x4C: "STS2",
                           0x50: "CTRL2", 0x54: "ADDR2"}),
    (0x40023000, "CRC", {}),
    (0xA0000000, "XMC", {0x00: "BK1CTRL1", 0x04: "BK1TMG1", 0x104: "BK1TMGWR1"}),
    (0xE000E000, "SCS", {0x08: "ACTLR", 0x10: "SYST_CSR", 0x14: "SYST_RVR", 0x18: "SYST_CVR", 0xD04: "SCB_ICSR",
                         0xD08: "SCB_VTOR", 0xD0C: "SCB_AIRCR", 0xD88: "SCB_CPACR"}),
]
SPECIAL = {0x6001FFFE: "LCD_CMD", 0x60020000: "LCD_DATA", 0x1FFFF800: "USD", 0x1FFFF810: "USD.EOPB0",
           0x080FF000: "SETTINGS_PAGE_0", 0x080FF800: "SETTINGS_PAGE_1"}


def register_name(address):
    if address in SPECIAL:
        return SPECIAL[address]
    if 0xE000E100 <= address < 0xE000E120:
        return "NVIC.ISER%d" % ((address - 0xE000E100) // 4)
    if 0xE000E180 <= address < 0xE000E1A0:
        return "NVIC.ICER%d" % ((address - 0xE000E180) // 4)
    if 0xE000E400 <= address < 0xE000E500:
        return "NVIC.IP[%d]" % (address - 0xE000E400)
    if 0x42000000 <= address < 0x44000000:
        offset = address - 0x42000000
        target = 0x40000000 + (offset >> 5)
        name = register_name(target & ~3)
        return "bitband(%s bit %d)" % (name or "0x%08x" % (target & ~3), ((offset & 0x1F) >> 2) + (target & 3) * 8)
    for base, name, registers in PERIPHERALS:
        if base <= address < base + (0x1000 if name == "SCS" else 0x400):
            offset = address - base
            return "%s.%s" % (name, registers.get(offset, "+0x%x" % offset)) if offset else (
                "%s" % name if 0 not in registers else "%s.%s" % (name, registers[0]))
    return None


def load_names(path):
    names, comments = {}, {}
    if path.exists():
        for line in path.read_text().splitlines():
            line = line.split("#", 1)[0].strip() if not line.lstrip().startswith(";") else ""
            if not line:
                continue
            parts = line.split(None, 2)
            address = int(parts[0], 16) & ~1
            names[address] = parts[1]
            if len(parts) > 2:
                comments[address] = parts[2]
    return names, comments


class Image:
    def __init__(self, data, base):
        self.data, self.base = data, base
        self.end = base + len(data)

    def word(self, address):
        offset = address - self.base
        return struct.unpack_from("<I", self.data, offset)[0] if 0 <= offset <= len(self.data) - 4 else None

    def string(self, address):
        offset = address - self.base
        if not 0 <= offset < len(self.data):
            return None
        end = self.data.find(b"\0", offset, offset + 80)
        if end - offset < 3:
            return None
        text = self.data[offset:end]
        if all(32 <= byte < 127 for byte in text):
            return text.decode()
        return None


def starts_like_function(image, address):
    """True when the halfword at address is PUSH {..., lr} (16-bit) or PUSH.W {..., lr}."""
    offset = address - image.base
    if not 0 <= offset <= len(image.data) - 4:
        return False
    first, second = struct.unpack_from("<HH", image.data, offset)
    return (first & 0xFF00) == 0xB500 or (first == 0xE92D and second & 0x4000)


def is_conditional(instruction):
    return instruction.cc not in (ARM_CC_AL, ARM_CC_INVALID)


def branch_target(instruction):
    for operand in instruction.operands:
        if operand.type == ARM_OP_IMM:
            return operand.imm
    return None


def explore(md, image, start, known_functions):
    """Instructions of the function at start, the calls it makes, and the literal addresses it reads."""
    instructions, calls, literals = {}, set(), set()
    work = [start]
    while work:
        address = work.pop()
        while image.base <= address < image.end and address not in instructions:
            offset = address - image.base
            decoded = next(md.disasm(image.data[offset:offset + 4], address, 1), None)
            if decoded is None:
                break
            instructions[address] = decoded
            mnemonic = decoded.mnemonic
            following = address + decoded.size
            for operand in decoded.operands:
                if operand.type == ARM_OP_MEM and operand.mem.base == ARM_REG_PC:
                    literal = ((address + 4) & ~3) + operand.mem.disp
                    literals.add(literal)
                    literals.add(literal + 4 if mnemonic.startswith("ldrd") else literal)
            if mnemonic in ("bl", "blx") and branch_target(decoded) is not None:
                calls.add(branch_target(decoded) & ~1)
                address = following
                continue
            if mnemonic in ("tbb", "tbh"):
                count = table_size(instructions, address)
                entry = 1 if mnemonic == "tbb" else 2
                for index in range(count):
                    raw = image.data[following - image.base + index * entry:][:entry]
                    if len(raw) < entry:
                        break
                    value = raw[0] if entry == 1 else struct.unpack("<H", raw)[0]
                    work.append(following + 2 * value)
                break
            ends = False
            if mnemonic in ("b", "b.w", "cbz", "cbnz") or (mnemonic.startswith("b") and len(mnemonic) <= 5
                                                           and branch_target(decoded) is not None
                                                           and mnemonic not in ("bic", "bics", "bfi", "bfc", "bkpt")):
                target = branch_target(decoded)
                conditional = is_conditional(decoded) or mnemonic in ("cbz", "cbnz")
                if target is not None:
                    if target & ~1 in known_functions and target & ~1 != start and not conditional:
                        calls.add(target & ~1)  # tail call
                    else:
                        work.append(target & ~1)
                ends = not conditional
            elif mnemonic == "bx" or (mnemonic.startswith("pop") and "pc" in decoded.op_str) or (
                    mnemonic.startswith("ldr") and decoded.op_str.startswith("pc")) or (
                    mnemonic in ("mov", "mov.w") and decoded.op_str.startswith("pc")):
                ends = not is_conditional(decoded)
            if ends:
                break
            address = following
    return instructions, calls, literals


def table_size(instructions, table_address):
    """Entries in a TBB/TBH table, from the `cmp rN, #k` before it (k + 1), or 0 if not found."""
    for address in sorted((a for a in instructions if a < table_address), reverse=True)[:6]:
        instruction = instructions[address]
        if instruction.mnemonic.startswith("cmp"):
            match = re.search(r"#(0x[0-9a-f]+|\d+)", instruction.op_str)
            if match:
                return int(match.group(1), 0) + 1
    return 0


def describe_value(value, image, names):
    if value is None:
        return None
    name = register_name(value)
    if name:
        return name
    if value & ~1 in names and image.base <= value < image.end:
        return names[value & ~1]
    if image.base <= value < image.end:
        text = image.string(value)
        if text:
            return '"%s"' % text
        return None
    if 0x20000000 <= value < 0x20038000:
        return "ram_%08x" % value
    return None


def annotate_function(start, instructions, image, names, comments):
    out = []
    title = names.get(start, "sub_%08x" % start)
    out.append("")
    out.append("; " + "=" * 92)
    out.append("; %s   @ %08x%s" % (title, start, ("   ; " + comments[start]) if start in comments else ""))
    out.append("; " + "=" * 92)
    known = {}
    targets = set()
    for instruction in instructions.values():
        if instruction.mnemonic.startswith(("b", "cb")) and branch_target(instruction) is not None:
            targets.add(branch_target(instruction) & ~1)
    for address in sorted(instructions):
        instruction = instructions[address]
        if address in targets and address != start:
            out.append("  loc_%08x:" % address)
        notes = []
        mnemonic, text = instruction.mnemonic, instruction.op_str
        operands = instruction.operands
        destination = operands[0].reg if operands and operands[0].type == ARM_OP_REG else None
        mem = next((operand.mem for operand in operands if operand.type == ARM_OP_MEM), None)
        new_value = None
        if mem is not None and mem.base == ARM_REG_PC:
            literal = ((address + 4) & ~3) + mem.disp
            value = image.word(literal)
            if mnemonic.startswith("ldr") and value is not None:
                description = describe_value(value, image, names)
                notes.append("=0x%08x%s" % (value, " " + description if description else ""))
                if mnemonic in ("ldr", "ldr.w"):
                    new_value = value
        elif mem is not None and mem.base in known and mem.index == 0:
            target = known[mem.base] + mem.disp
            description = describe_value(target, image, names)
            if description:
                notes.append(description)
        if mnemonic in ("adr", "adr.w", "add") and len(operands) == 2 and operands[1].type == ARM_OP_IMM \
                and "pc" not in text.split(",")[0] and (mnemonic.startswith("adr") or ", pc," in text):
            target = ((address + 4) & ~3) + operands[1].imm
            description = describe_value(target, image, names)
            notes.append("0x%08x%s" % (target, " " + description if description else ""))
            new_value = target
        if mnemonic in ("bl", "blx", "b", "b.w") and branch_target(instruction) is not None:
            target = branch_target(instruction) & ~1
            if target in names:
                notes.append(names[target])
        if mnemonic in ("movw", "movs", "mov", "mov.w") and destination is not None and len(operands) == 2:
            if operands[1].type == ARM_OP_IMM:
                new_value = operands[1].imm & 0xFFFFFFFF
            elif operands[1].type == ARM_OP_REG and operands[1].reg in known:
                new_value = known[operands[1].reg]
        if mnemonic == "movt" and destination in known:
            new_value = (known[destination] & 0xFFFF) | (operands[1].imm << 16)
            description = describe_value(new_value, image, names)
            notes.append("=0x%08x%s" % (new_value, " " + description if description else ""))
        source = None
        if mnemonic in ("adds", "add", "add.w", "subs", "sub", "sub.w") and destination is not None:
            if len(operands) == 3 and operands[1].type == ARM_OP_REG and operands[2].type == ARM_OP_IMM:
                source, immediate = operands[1].reg, operands[2].imm
            elif len(operands) == 2 and operands[1].type == ARM_OP_IMM:
                source, immediate = destination, operands[1].imm
        if source is not None and source in known:
            sign = -1 if mnemonic.startswith("sub") else 1
            new_value = (known[source] + sign * immediate) & 0xFFFFFFFF
            description = describe_value(new_value, image, names)
            if description:
                notes.append(description)
        writes = set(reg for reg in instruction.regs_access()[1])
        for reg in writes:
            known.pop(reg, None)
        if mnemonic in ("bl", "blx"):
            for reg in list(known):
                if reg not in CALLEE_SAVED:  # a call may change r0-r3, r12 and lr
                    known.pop(reg)
        if new_value is not None and destination is not None:
            known[destination] = new_value
        line = "    %08x:  %-8s %-30s" % (address, mnemonic, text)
        out.append(line + ("; " + "; ".join(notes) if notes else "").rstrip())
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image", type=Path, help="decrypted stock application (.bin)")
    parser.add_argument("-o", "--output", type=Path, required=True, help="listing to write")
    parser.add_argument("--base", type=lambda text: int(text, 0), default=0x08001000,
                        help="load address of the image (default: 0x08001000)")
    parser.add_argument("--names", type=Path, default=Path(__file__).with_name("names.txt"),
                        help="names file (default: names.txt beside this script)")
    parser.add_argument("--only", type=lambda text: int(text, 16), action="append",
                        help="list only this function (hex start address); repeatable")
    args = parser.parse_args()

    image = Image(args.image.read_bytes(), args.base)
    names, comments = load_names(args.names)
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
    md.detail = True

    # The vector table ends at the first word that is neither zero nor a Thumb address in the image.
    vectors = []
    for index in range(1, 256):
        value = image.word(args.base + 4 * index)
        if value == 0:
            continue
        if not (value & 1 and image.base <= value < image.end):
            break
        vectors.append((index, value & ~1))
    vector_names = {0: "sp", 1: "Reset_Handler", 2: "NMI_Handler", 3: "HardFault_Handler", 4: "MemManage_Handler",
                    5: "BusFault_Handler", 6: "UsageFault_Handler", 11: "SVC_Handler", 12: "DebugMon_Handler",
                    14: "PendSV_Handler", 15: "SysTick_Handler"}
    shared = {address for _, address in vectors if sum(1 for _, other in vectors if other == address) > 2}
    for index, address in vectors:
        default = "Default_Handler" if address in shared else vector_names.get(index, "IRQ%d_Handler" % (index - 16))
        names.setdefault(address, default)

    functions = {}
    pending = [address for _, address in vectors] + [a for a in names if image.base <= a < image.end]
    known_functions = set(pending)
    # Function pointers stored in data (menu tables, callbacks): odd addresses inside the image whose
    # target starts with a PUSH that saves LR.
    for offset in range(0, len(image.data) - 3, 4):
        value = image.word(image.base + offset)
        if value & 1 and image.base <= value < image.end and starts_like_function(image, value & ~1):
            pending.append(value & ~1)
            known_functions.add(value & ~1)
    while pending:
        start = pending.pop()
        if start in functions:
            continue
        instructions, calls, literals = explore(md, image, start, known_functions)
        functions[start] = instructions
        # Function pointers loaded by code (callbacks passed as arguments).
        for literal in literals:
            value = image.word(literal)
            if value and value & 1 and image.base <= value < image.end:
                calls.add(value & ~1)
        for call in calls:
            if image.base <= call < image.end and call not in functions:
                known_functions.add(call)
                pending.append(call)

    starts = sorted(args.only) if args.only else sorted(functions)
    lines = ["; ZT702S stock application, annotated listing (scripts/zt702s/annotate.py)",
             "; base 0x%08x, %d functions, %d instructions" % (
                 args.base, len(functions), sum(len(body) for body in functions.values())),
             "; Vector table:"]
    lines += [";   [%3d] %08x %s" % (index, address, names.get(address, "")) for index, address in vectors]
    for start in starts:
        lines += annotate_function(start, functions[start], image, names, comments)
    args.output.write_text("\n".join(lines) + "\n")
    print("%d functions, %d instructions -> %s" % (
        len(functions), sum(len(body) for body in functions.values()), args.output))


if __name__ == "__main__":
    main()
