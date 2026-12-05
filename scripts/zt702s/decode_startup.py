#!/usr/bin/env python3
"""Summarise a log from emulate_startup.py: clocks, pin modes, pin changes, peripheral registers and
the LCD command stream.

Register names follow the AT32F403A reference manual. Field decoding assumes the STM32F1-compatible
layouts the AT32F403A shares (GPIO CFGLR/CFGHR, DMA channels, timer offsets).
"""
import argparse
from pathlib import Path

PORTS = {0x40010800: "A", 0x40010C00: "B", 0x40011000: "C", 0x40011400: "D", 0x40011800: "E"}
OUTPUT_MODE = {1: "10MHz", 2: "2MHz", 3: "50MHz"}
OUTPUT_TYPE = {0: "push-pull", 1: "open-drain", 2: "AF push-pull", 3: "AF open-drain"}
PERIPHERALS = [
    (0x40000000, "TMR2"), (0x40000400, "TMR3"), (0x40000800, "TMR4"), (0x40000C00, "TMR5"),
    (0x40001800, "TMR12"), (0x40001C00, "TMR13"), (0x40002000, "TMR14"), (0x40003000, "WDT"),
    (0x40003800, "SPI2"), (0x40006C00, "BPR"), (0x40007000, "PWR"), (0x40007400, "DAC"),
    (0x40010000, "IOMUX"), (0x40010400, "EXINT"), (0x40012C00, "TMR1"), (0x40013400, "TMR8"),
    (0x40013800, "USART1"), (0x40013C00, "ADC3"), (0x40014C00, "TMR9"), (0x40015000, "TMR10"),
    (0x40020000, "DMA1"), (0x40020400, "DMA2"), (0x40021000, "CRM"), (0x40022000, "FLASH"),
    (0xA0000000, "XMC"), (0xE000E100, "NVIC"), (0xE000ED00, "SCB"),
]
LCD_COMMAND = 0x6001FFFE
LCD_DATA = 0x60020000


def read_log(path: Path):
    writes = []  # (pc, word address, new word value, raw address, raw value)
    lcd = []
    final = {}
    for line in path.read_text().splitlines():
        fields = line.split()
        if not fields or fields[0] not in ("W", "BW"):
            continue
        pc, address = int(fields[1], 16), int(fields[2], 16)
        if fields[0] == "W":
            size, value = int(fields[3]), int(fields[4], 16)
            if address in (LCD_COMMAND, LCD_DATA):
                lcd.append((address == LCD_COMMAND, value))
                continue
            word, shift = address & ~3, (address & 3) * 8
            mask = ((1 << (size * 8)) - 1) << shift
            final[word] = (final.get(word, 0) & ~mask) | ((value << shift) & mask)
            writes.append((pc, word, final[word], address, value))
        else:
            bit, value = (int(part) for part in fields[3][3:].split("="))
            old = final.get(address, 0)
            final[address] = (old | (1 << bit)) if value else (old & ~(1 << bit))
            writes.append((pc, address, final[address], address, final[address]))
    return writes, final, lcd


def output_levels(writes):
    """Pin levels from ODR, set/clear (BSRR) and clear (BRR) writes, in order."""
    levels = {}
    changes = []
    for pc, word, _, address, value in writes:
        port = PORTS.get(address & ~0x3FF)
        offset = address & 0x3FF
        if port is None or offset not in (0x0C, 0x10, 0x14):
            continue
        if offset == 0x0C:
            update = {pin: value >> pin & 1 for pin in range(16)}
        elif offset == 0x10:
            update = {pin: 1 for pin in range(16) if value >> pin & 1}
            update.update({pin: 0 for pin in range(16) if value >> (pin + 16) & 1})
        else:
            update = {pin: 0 for pin in range(16) if value >> pin & 1}
        for pin, level in update.items():
            levels[port, pin] = level
        changes.append((pc, " ".join("P%s%d=%d" % (port, pin, level) for pin, level in sorted(update.items()))))
    return levels, changes


def describe_pins(final, levels):
    lines = []
    for base, port in PORTS.items():
        low, high = final.get(base), final.get(base + 4)
        pins = []
        for pin in range(16):
            register = low if pin < 8 else high
            if register is None:
                continue
            nibble = (register >> ((pin % 8) * 4)) & 0xF
            mode, config = nibble & 3, nibble >> 2
            if mode:
                text = "%s %s" % (OUTPUT_TYPE[config], OUTPUT_MODE[mode])
            elif config == 0:
                text = "analog"
            elif config == 1:
                continue  # floating input, the reset state
            elif config == 2:
                level = levels.get((port, pin))
                text = "input pull-up" if level == 1 else "input pull-down" if level == 0 else "input pull-?"
            else:
                text = "reserved"
            pins.append("P%s%d: %s" % (port, pin, text))
        lines.append("GPIO%s  CFGLR=%s CFGHR=%s" % (port, "%08x" % low if low is not None else "-",
                                                    "%08x" % high if high is not None else "-"))
        lines.extend("    " + pin for pin in pins)
    return lines


def describe_clock(final):
    cfg = final.get(0x40021004)
    if cfg is None:
        return ["CRM_CFG not written"]
    raw = ((cfg >> 29) & 3) << 4 | ((cfg >> 18) & 0xF)
    multiplier = raw + 2 if raw <= 14 else 16 if raw == 15 else raw + 1
    lines = ["CRM_CFG = %08x: system clock %s, PLL source %s, PLL x%d" % (
        cfg, ("HICK", "HEXT", "PLL", "?")[cfg & 3], "HEXT" if cfg >> 16 & 1 else "HICK/2", multiplier)]
    for crystal in (8, 12, 16):
        lines.append("    with a %d MHz crystal: %d MHz" % (crystal, crystal * multiplier))
    for address, name in [(0x40021014, "AHBEN"), (0x40021018, "APB2EN"), (0x4002101C, "APB1EN")]:
        if address in final:
            lines.append("%s = %08x" % (name, final[address]))
    return lines


def describe_lcd(lcd, limit):
    commands = []
    for is_command, value in lcd:
        if is_command:
            commands.append([value, 0, []])
        elif commands:
            commands[-1][1] += 1
            if len(commands[-1][2]) < 16:
                commands[-1][2].append(value)
    lines = ["%d commands" % len(commands)]
    for command, count, data in commands[:limit]:
        lines.append("cmd %02x  data[%d] %s" % (command, count, " ".join("%02x" % value for value in data)))
    if len(commands) > limit:
        lines.append("...")
    return lines


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="log written by emulate_startup.py")
    parser.add_argument("--lcd-commands", type=int, default=24, help="LCD commands to list (default: 24)")
    parser.add_argument("--pin-changes", type=int, default=60, help="pin changes to list (default: 60)")
    args = parser.parse_args()

    writes, final, lcd = read_log(args.log)
    levels, changes = output_levels(writes)
    sections = [
        ("Clocks", describe_clock(final)),
        ("Pin modes (floating inputs omitted)", describe_pins(final, levels)),
        ("Pin changes in order", ["%08x  %s" % change for change in changes[:args.pin_changes]]),
        ("Final register values", [
            "%-6s " % name + " ".join("+%03x=%08x" % (address - base, final[address])
                                      for address in sorted(final) if base <= address < base + 0x400)
            for base, name in PERIPHERALS if any(base <= address < base + 0x400 for address in final)]),
        ("LCD (command 0x%08X, data 0x%08X)" % (LCD_COMMAND, LCD_DATA), describe_lcd(lcd, args.lcd_commands)),
    ]
    for title, lines in sections:
        print("== %s ==" % title)
        print("\n".join(lines))
        print()


if __name__ == "__main__":
    main()
