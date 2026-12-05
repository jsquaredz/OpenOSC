#!/usr/bin/env python3
"""Board manifests: the single source of parameters shared by C++, PlatformIO and tools."""
from dataclasses import dataclass
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MANIFESTS = ROOT / "config/boards"
VECTOR_BASE = 0x08040400  # The STM32H7B0 boards: the application above OpenOSC Recovery.
# Per MCU family: its Flash erase unit, and the application's default origin.
MCUS = {
    "stm32h7b0": {"sector_bytes": 8192, "vector_base": VECTOR_BASE},
    # ZT702S: the stock bootloader's 4 KiB stay below the application (docs/ZT702S.md).
    "at32f403a": {"sector_bytes": 2048, "vector_base": 0x08001000},
}


@dataclass(frozen=True)
class Board:
    id: str
    name: str
    model: int
    image_board_id: int
    flash_end: int
    mcu: str = "stm32h7b0"

    @property
    def vector_base(self):
        return MCUS[self.mcu]["vector_base"]

    @property
    def recovery(self):
        """True when OpenOSC Recovery installs this board's application (.OSC packages)."""
        return self.mcu == "stm32h7b0"

    @property
    def max_payload(self):
        return self.flash_end - self.vector_base


def available():
    return tuple(sorted(path.stem for path in MANIFESTS.glob("*.json")))


def recovery_boards():
    """The boards whose applications OpenOSC Recovery installs (.OSC packages)."""
    return tuple(board_id for board_id in available() if load(board_id).recovery)


def load(board_id):
    if board_id not in available():
        raise ValueError(f"unknown board {board_id!r}; expected one of {', '.join(available())}")
    data = json.loads((MANIFESTS / f"{board_id}.json").read_text())
    board = Board(data["id"], data["name"], int(data["model"]), int(data["image_board_id"], 16),
                  int(data["flash_end"], 16), data.get("mcu", "stm32h7b0"))
    if board.id != board_id:
        raise ValueError(f"inconsistent manifest for {board_id}")
    if board.mcu not in MCUS:
        raise ValueError(f"unknown MCU {board.mcu!r} for {board_id}")
    if board.flash_end % MCUS[board.mcu]["sector_bytes"] or board.flash_end <= board.vector_base:
        raise ValueError(f"invalid Flash limit for {board_id}")
    return board
