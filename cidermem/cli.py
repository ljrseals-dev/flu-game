"""Command-line interface for CiderMem layout inspection."""
from __future__ import annotations

import argparse

from .layout import (
    BYTES_PER_KIB,
    META_ORDER,
    PRESET_KIB,
    RECORD_BYTES,
    STRUCT_ORDER,
    ZONE_ORDER,
    ZONE_RATIOS,
    STRUCT_RATIOS,
    calculate_two_level_layout,
)


def _render(capacity_kib: int) -> str:
    total = capacity_kib * BYTES_PER_KIB
    layout = calculate_two_level_layout(total)
    lines = [
        f"CiderMem two-level layout: {capacity_kib} KiB ({total:,} bytes)",
        "OUTER TRUST/FUNCTION ZONES",
        f"{'zone':<7}{'ratio':>8}{'assigned':>14}{'allocatable':>15}{'slack':>12}",
    ]
    for zone in ZONE_ORDER:
        item = layout["zones"][zone]
        lines.append(
            f"{zone:<7}{ZONE_RATIOS[zone]:>7}%"
            f"{item['assigned_bytes']:>14,}{item['allocatable_bytes']:>15,}"
            f"{item['slack_bytes']:>12,}"
        )
    lines.append(
        f"{'TOTAL':<7}{'100%':>8}{layout['assigned_bytes']:>14,}"
        f"{layout['allocatable_bytes']:>15,}{layout['slack_bytes']:>12,}"
    )
    lines.extend(["", "INNER STRUCTURE SUB-ARENAS (within each outer zone)"])
    lines.append(
        f"{'zone/structure':<20}{'ratio':>8}{'assigned':>14}"
        f"{'records':>12}{'record B':>12}{'slack':>12}"
    )
    for zone in ZONE_ORDER:
        for struct in STRUCT_ORDER:
            item = layout["zones"][zone]["structures"][struct]
            if struct == "meta":
                for kind in META_ORDER:
                    rec = item["records"][kind]
                    label = f"{zone}/{struct}:{kind}"
                    lines.append(
                        f"{label:<20}{'—':>8}{rec['assigned_bytes']:>14,}"
                        f"{rec['capacity_records']:>12,}{rec['record_bytes']:>12,}"
                        f"{rec['slack_bytes']:>12,}"
                    )
            else:
                lines.append(
                    f"{zone}/{struct:<15}{STRUCT_RATIOS[struct]:>7}%"
                    f"{item['assigned_bytes']:>14,}{item['capacity_records']:>12,}"
                    f"{RECORD_BYTES[struct]:>12,}{item['slack_bytes']:>12,}"
                )
    lines.extend([
        "",
        "NOTE: assigned bytes include record capacity and explicit sub-arena slack.",
        "This is a capacity plan, not evidence of runtime allocation or persistence.",
    ])
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="cider", description="CiderMem byte-budget tools")
    subparsers = parser.add_subparsers(dest="command", required=True)
    layout_parser = subparsers.add_parser(
        "layout", help="print exact outer and inner byte budgets"
    )
    choice = layout_parser.add_mutually_exclusive_group(required=True)
    choice.add_argument(
        "--kb", nargs="+", type=int, metavar="KIB",
        help="one or more capacities in KiB (1 KiB = 1024 bytes)",
    )
    choice.add_argument(
        "--capacity-kb", type=int,
        help="one capacity in KiB (compatibility alias)",
    )
    choice.add_argument(
        "--all", action="store_true", help="print 32/128/512/1024 KiB presets"
    )
    args = parser.parse_args(argv)
    if args.command == "layout":
        capacities = (
            list(PRESET_KIB) if args.all
            else args.kb if args.kb is not None
            else [args.capacity_kb]
        )
        if any(value <= 0 for value in capacities):
            parser.error("capacities must be positive integers")
        print("\n\n".join(_render(value) for value in capacities))
        return 0
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
