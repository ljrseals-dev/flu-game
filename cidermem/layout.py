"""Deterministic five-zone byte-budget calculation.

The ratios are percentages of the entire configured arena. Largest-remainder
allocation makes every result integral while preserving the exact total.
"""
from __future__ import annotations
from typing import Final

ZONE_RATIOS: Final[dict[str, int]] = {
    "U": 20,  # User-authored facts: highest-trust protected zone.
    "T": 25,  # Tool, CI, and subagent evidence.
    "A": 15,  # Assistant-generated working memory.
    "R": 25,  # Retrieval/index working area.
    "M": 15,  # Metadata and provenance overhead.
}
ZONE_ORDER: Final[tuple[str, ...]] = tuple(ZONE_RATIOS)
RATIO_TOTAL: Final[int] = 100
BYTES_PER_KIB: Final[int] = 1024


def calculate_layout(capacity_bytes: int) -> dict[str, int]:
    """Return exact zone byte allocations summing to capacity_bytes.

    Remainder bytes go to zones with the largest fractional remainder;
    ties are resolved by declared U/T/A/R/M order for reproducibility.
    """
    if isinstance(capacity_bytes, bool) or not isinstance(capacity_bytes, int):
        raise TypeError("capacity_bytes must be an integer")
    if capacity_bytes <= 0:
        raise ValueError("capacity_bytes must be positive")
    allocations = {
        zone: (capacity_bytes * ratio) // RATIO_TOTAL
        for zone, ratio in ZONE_RATIOS.items()
    }
    fractions = {
        zone: (capacity_bytes * ratio) % RATIO_TOTAL
        for zone, ratio in ZONE_RATIOS.items()
    }
    # Largest-remainder method: distribute at most four leftover bytes.
    remainder = capacity_bytes - sum(allocations.values())
    ranked = sorted(ZONE_ORDER, key=lambda zone: (-fractions[zone], ZONE_ORDER.index(zone)))
    for zone in ranked[:remainder]:
        allocations[zone] += 1
    assert sum(allocations.values()) == capacity_bytes
    return allocations
