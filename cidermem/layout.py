"""Deterministic two-level CiderMem byte-budget model.

The outer arena is partitioned by trust/function (U/T/A/R/M). Each outer
zone is independently partitioned by record structure. All splits use the
largest-remainder method with declared-order tie breaking.

This module plans capacity only; it does not claim that these records are
already allocated or persisted by a runtime store.
"""
from __future__ import annotations

from typing import Final

ZONE_RATIOS: Final[dict[str, int]] = {
    "U": 20,
    "T": 25,
    "A": 15,
    "R": 25,
    "M": 15,
}
ZONE_ORDER: Final[tuple[str, ...]] = tuple(ZONE_RATIOS)
STRUCT_RATIOS: Final[dict[str, int]] = {
    "index": 15,
    "entity": 15,
    "edge": 20,
    "page": 20,
    "meta": 30,
}
STRUCT_ORDER: Final[tuple[str, ...]] = tuple(STRUCT_RATIOS)
META_RATIOS: Final[dict[str, int]] = {"provenance": 70, "journal": 30}
META_ORDER: Final[tuple[str, ...]] = tuple(META_RATIOS)
RECORD_BYTES: Final[dict[str, int]] = {
    "index": 16,
    "entity": 32,
    "edge": 24,
    "page": 64,
    "provenance": 64,
    "journal": 24,
}
RATIO_TOTAL: Final[int] = 100
BYTES_PER_KIB: Final[int] = 1024
PRESET_KIB: Final[tuple[int, ...]] = (32, 128, 512, 1024)


def _validate_capacity(capacity_bytes: int) -> None:
    if isinstance(capacity_bytes, bool) or not isinstance(capacity_bytes, int):
        raise TypeError("capacity_bytes must be an integer")
    if capacity_bytes <= 0:
        raise ValueError("capacity_bytes must be positive")


def _split(total: int, ratios: dict[str, int]) -> dict[str, int]:
    """Split total bytes exactly using deterministic largest remainders."""
    if sum(ratios.values()) != RATIO_TOTAL:
        raise ValueError("ratios must sum to 100")
    order = tuple(ratios)
    result = {name: (total * ratio) // RATIO_TOTAL for name, ratio in ratios.items()}
    remainders = {
        name: (total * ratio) % RATIO_TOTAL for name, ratio in ratios.items()
    }
    left = total - sum(result.values())
    ranked = sorted(order, key=lambda name: (-remainders[name], order.index(name)))
    for name in ranked[:left]:
        result[name] += 1
    if sum(result.values()) != total:
        raise AssertionError("largest-remainder split did not conserve bytes")
    return result


def calculate_layout(capacity_bytes: int) -> dict[str, int]:
    """Return the P0 outer trust/function allocation (backward compatible)."""
    _validate_capacity(capacity_bytes)
    return _split(capacity_bytes, ZONE_RATIOS)


def calculate_two_level_layout(capacity_bytes: int) -> dict:
    """Return exact outer/inner budgets, record capacities, and slack.

    The five structure sub-arenas partition every outer zone. The meta
    sub-arena is further split 70/30 between provenance and journal records.
    Record capacity is floor(assigned_bytes / record_size); the remainder is
    explicit slack and is never counted as allocatable record capacity.
    """
    _validate_capacity(capacity_bytes)
    outer = calculate_layout(capacity_bytes)
    zones: dict[str, dict] = {}
    for zone in ZONE_ORDER:
        structure_bytes = _split(outer[zone], STRUCT_RATIOS)
        structures: dict[str, dict] = {}
        for struct in STRUCT_ORDER:
            if struct == "meta":
                meta_parts = _split(structure_bytes[struct], META_RATIOS)
                records = {}
                for kind in META_ORDER:
                    assigned = meta_parts[kind]
                    size = RECORD_BYTES[kind]
                    count = assigned // size
                    records[kind] = {
                        "assigned_bytes": assigned,
                        "record_bytes": size,
                        "capacity_records": count,
                        "allocatable_bytes": count * size,
                        "slack_bytes": assigned - count * size,
                    }
                structures[struct] = {
                    "assigned_bytes": structure_bytes[struct],
                    "records": records,
                    "capacity_records": sum(v["capacity_records"] for v in records.values()),
                    "allocatable_bytes": sum(v["allocatable_bytes"] for v in records.values()),
                    "slack_bytes": sum(v["slack_bytes"] for v in records.values()),
                }
            else:
                assigned = structure_bytes[struct]
                size = RECORD_BYTES[struct]
                count = assigned // size
                structures[struct] = {
                    "assigned_bytes": assigned,
                    "record_bytes": size,
                    "capacity_records": count,
                    "allocatable_bytes": count * size,
                    "slack_bytes": assigned - count * size,
                }
        zones[zone] = {
            "assigned_bytes": outer[zone],
            "structures": structures,
            "inner_assigned_bytes": sum(v["assigned_bytes"] for v in structures.values()),
            "allocatable_bytes": sum(v["allocatable_bytes"] for v in structures.values()),
            "slack_bytes": sum(v["slack_bytes"] for v in structures.values()),
        }

    assigned_total = sum(v["assigned_bytes"] for v in zones.values())
    allocatable_total = sum(v["allocatable_bytes"] for v in zones.values())
    slack_total = sum(v["slack_bytes"] for v in zones.values())
    if assigned_total != capacity_bytes:
        raise AssertionError("outer zone budgets do not sum to arena capacity")
    if allocatable_total + slack_total != assigned_total:
        raise AssertionError("record capacity plus slack does not reconcile")
    return {
        "capacity_bytes": capacity_bytes,
        "zones": zones,
        "assigned_bytes": assigned_total,
        "allocatable_bytes": allocatable_total,
        "slack_bytes": slack_total,
    }
