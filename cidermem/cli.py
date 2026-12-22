"""Command-line interface for CiderMem layout inspection."""
from __future__ import annotations
import argparse
from .layout import BYTES_PER_KIB, ZONE_ORDER, ZONE_RATIOS, calculate_layout

PRESET_KIB = (32, 128, 512, 1024)


def _render(capacity_kib: int) -> str:
    capacity_bytes = capacity_kib * BYTES_PER_KIB
    layout = calculate_layout(capacity_bytes)
    lines = [f"CiderMem layout: {capacity_kib} KiB ({capacity_bytes} bytes)",
             "zone  ratio  bytes"]
    for zone in ZONE_ORDER:
        lines.append(f"{zone:<5} {ZONE_RATIOS[zone]:>3}%  {layout[zone]:>7}")
    lines.append(f"TOTAL 100%  {sum(layout.values()):>7}")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="cider", description="CiderMem byte-budget tools")
    subparsers = parser.add_subparsers(dest="command", required=True)
    layout_parser = subparsers.add_parser("layout", help="print exact five-zone byte allocations")
    choice = layout_parser.add_mutually_exclusive_group(required=True)
    choice.add_argument("--capacity-kb", type=int, help="arena capacity in KiB (1 KiB = 1024 bytes)")
    choice.add_argument("--all", action="store_true", help="print all acceptance presets")
    args = parser.parse_args(argv)
    if args.command == "layout":
        capacities = PRESET_KIB if args.all else (args.capacity_kb,)
        if any(value <= 0 for value in capacities):
            parser.error("capacity must be a positive integer")
        print("\n\n".join(_render(value) for value in capacities))
        return 0
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
