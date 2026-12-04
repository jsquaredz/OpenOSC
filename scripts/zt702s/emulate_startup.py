#!/usr/bin/env python3
"""Run the ZT702S stock firmware's start-up code in an emulator and log its peripheral accesses.

The input is the decrypted stock application (scripts/bin_to_ztk.py --unpack --model 702S). The
emulator answers peripheral reads with a small model, enough to get through clock, GPIO, timer,
DMA, SPI and LCD set-up:

- RCC ready flags follow their enable bits and SWS follows SW;
- GPIO input registers read high (the power key on PE3 must read high or the firmware powers off);
- any other register read more than 20 times in a row (a status poll) returns all-set, all-clear,
  then random values in turn.

Interrupts are not simulated. Peripheral bit-band aliases (0x42000000) are translated into normal
register accesses; SRAM bit-band aliases (0x22000000) into RAM bytes.

Log lines:
    W <pc> <address> <size> <value>     register write
    R <pc> <address> <size> <value>     register read (the first 3 of each run of reads)
    BW <pc> <word> bit<n>=<0|1>         bit-band write
    BR <pc> <word> bit<n>               bit-band read
    # STOP <error> at <pc>              emulation stopped on an error

Requires `unicorn` (see requirements.txt).
"""
import argparse
import collections
from pathlib import Path
import random
import struct

from unicorn import Uc, UcError, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_BLOCK
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_SP

FLASH = 0x08000000
FLASH_SIZE = 0x100000
SRAM = 0x20000000
SRAM_SIZE = 0x40000
PERIPHERALS = 0x40000000
PERIPHERALS_SIZE = 0x30000
GPIO_IDR = (0x40010808, 0x40010C08, 0x40011008, 0x40011408, 0x40011808)
RCC_CTRL = 0x40021000
RCC_CFG = 0x40021004
POLL_LIMIT = 20
CHUNK = 200_000


class Emulator:
    def __init__(self, image: bytes, base: int, log, seed: int):
        self.log = log
        self.rnd = random.Random(seed)
        self.shadow = {}
        self.reads = collections.Counter()
        self.blocks = collections.Counter()
        uc = self.uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        uc.mem_map(FLASH, FLASH_SIZE)
        uc.mem_write(base, image)
        uc.mem_map(0, FLASH_SIZE)  # boot alias of Flash
        uc.mem_write(base - FLASH, image)
        uc.mem_map(SRAM, SRAM_SIZE)
        uc.mem_map(0x1FFF0000, 0x10000)  # system memory and user system data (option bytes)
        uc.mem_write(0x1FFFF800, b"\xff" * 0x800)
        for start, size in [(PERIPHERALS, PERIPHERALS_SIZE), (0x50000000, 0x40000),
                            (0x60000000, 0x10000000), (0xA0000000, 0x10000), (0xE0000000, 0x100000)]:
            uc.mmio_map(start, size, self._reader(start), None, self._writer(start), None)
        uc.mmio_map(0x42000000, PERIPHERALS_SIZE * 32, self._bitband_read, None, self._bitband_write, None)
        uc.mmio_map(0x22000000, SRAM_SIZE * 32, self._sram_bitband_read, None, self._sram_bitband_write, None)
        uc.hook_add(UC_HOOK_BLOCK, lambda _uc, address, _size, _ud: self.blocks.update((address,)))
        sp, self.reset = struct.unpack_from("<II", image)
        uc.reg_write(UC_ARM_REG_SP, sp)

    def pc(self) -> int:
        return self.uc.reg_read(UC_ARM_REG_PC)

    def read_register(self, address: int, size: int) -> int:
        self.reads[address] += 1
        word = address & ~3
        value = self.shadow.get(word, 0)
        if word == RCC_CTRL:
            value |= ((value & 1) << 1) | ((value & (1 << 16)) << 1) | ((value & (1 << 24)) << 1)
        elif word == RCC_CFG:
            value = (value & ~0xC) | ((value & 3) << 2)
        elif word in GPIO_IDR:
            value = 0xFFFF
        elif self.reads[address] > POLL_LIMIT:
            step = self.reads[address] // POLL_LIMIT % 3
            value = 0xFFFFFFFF if step == 1 else 0 if step == 2 else self.rnd.getrandbits(32)
        value = (value >> ((address & 3) * 8)) & ((1 << (size * 8)) - 1)
        if self.reads[address] <= 3:
            self.log.write("R %08x %08x %d %08x\n" % (self.pc(), address, size, value))
        return value

    def write_register(self, address: int, size: int, value: int) -> None:
        self.reads[address] = 0
        word = address & ~3
        shift = (address & 3) * 8
        mask = ((1 << (size * 8)) - 1) << shift
        self.shadow[word] = (self.shadow.get(word, 0) & ~mask) | ((value << shift) & mask)
        self.log.write("W %08x %08x %d %08x\n" % (self.pc(), address, size, value))

    def _reader(self, start):
        return lambda _uc, offset, size, _ud: self.read_register(start + offset, size)

    def _writer(self, start):
        return lambda _uc, offset, size, value, _ud: self.write_register(start + offset, size, value)

    @staticmethod
    def _bitband_target(offset: int, region: int):
        byte = region + (offset >> 5)
        return byte & ~3, ((offset & 0x1F) >> 2) + (byte & 3) * 8

    def _bitband_read(self, _uc, offset, _size, _ud):
        word, bit = self._bitband_target(offset, PERIPHERALS)
        self.log.write("BR %08x %08x bit%d\n" % (self.pc(), word, bit))
        return (self.read_register(word, 4) >> bit) & 1

    def _bitband_write(self, _uc, offset, _size, value, _ud):
        word, bit = self._bitband_target(offset, PERIPHERALS)
        old = self.shadow.get(word, 0)
        self.log.write("BW %08x %08x bit%d=%d\n" % (self.pc(), word, bit, value & 1))
        self.write_register(word, 4, (old | (1 << bit)) if value & 1 else (old & ~(1 << bit)))

    def _sram_bitband_read(self, uc, offset, _size, _ud):
        address, bit = SRAM + (offset >> 5), (offset & 0x1F) >> 2
        return (uc.mem_read(address, 1)[0] >> bit) & 1

    def _sram_bitband_write(self, uc, offset, _size, value, _ud):
        address, bit = SRAM + (offset >> 5), (offset & 0x1F) >> 2
        byte = uc.mem_read(address, 1)[0]
        uc.mem_write(address, bytes([(byte | (1 << bit)) if value & 1 else (byte & ~(1 << bit))]))

    def run(self, budget: int) -> int:
        start = self.reset
        executed = 0
        while executed < budget:
            try:
                self.uc.emu_start(start | 1, 0, count=CHUNK)
            except UcError as error:
                self.log.write("# STOP %s at %08x\n" % (error, self.pc()))
                print("stopped: %s at 0x%08x" % (error, self.pc()))
                break
            executed += CHUNK
            start = self.pc()
        return executed


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image", type=Path, help="decrypted stock application (.bin)")
    parser.add_argument("-o", "--log", type=Path, required=True, help="peripheral access log to write")
    parser.add_argument("--base", type=lambda text: int(text, 0), default=0x08001000,
                        help="load address of the image (default: 0x08001000)")
    parser.add_argument("--instructions", type=int, default=80_000_000,
                        help="instruction budget (default: 80,000,000)")
    parser.add_argument("--seed", type=int, default=1, help="seed for the random poll answers (default: 1)")
    args = parser.parse_args()

    image = args.image.read_bytes()
    with args.log.open("w") as log:
        emulator = Emulator(image, args.base, log, args.seed)
        executed = emulator.run(args.instructions)
    print("executed about %d instructions" % executed)
    print("hottest blocks: " + ", ".join("0x%08x x%d" % item for item in emulator.blocks.most_common(6)))


if __name__ == "__main__":
    main()
