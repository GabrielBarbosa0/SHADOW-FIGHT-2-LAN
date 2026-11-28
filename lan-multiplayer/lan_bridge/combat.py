"""Real-HP experimental wire format; not the legacy magic-charge authority."""
from dataclasses import dataclass
import math
import struct

from .protocol import ProtocolError

COMBAT_HP = struct.Struct("!IIIIfIII")


@dataclass(frozen=True)
class CombatHealth:
    session: int
    version: int
    sequence: int
    epoch: int
    hp: float
    owner: int
    dead: int
    result: int

    def encode(self) -> bytes:
        if not 0 < self.session <= 0xFFFFFFFF or self.version != 1:
            raise ProtocolError("Invalid combat session/schema")
        if not 0 < self.sequence <= 0x7FFFFFFF or not 0 <= self.epoch <= 1000:
            raise ProtocolError("Invalid combat sequence/epoch")
        if not math.isfinite(self.hp) or not 0 <= self.hp <= 1:
            raise ProtocolError("Invalid combat HP")
        if self.owner not in (1, 2) or self.dead not in (0, 1):
            raise ProtocolError("Invalid combat owner/death flag")
        if not 0 <= self.result <= 0x7FFFFFFF:
            raise ProtocolError("Invalid observed result")
        return COMBAT_HP.pack(self.session, self.version, self.sequence, self.epoch,
                              self.hp, self.owner, self.dead, self.result)

    @classmethod
    def decode(cls, payload: bytes) -> "CombatHealth":
        if len(payload) != COMBAT_HP.size:
            raise ProtocolError("Invalid combat payload length")
        value = cls(*COMBAT_HP.unpack(payload))
        value.encode()
        return value
