import contextlib
import io
import unittest

from cidermem.cli import main
from cidermem.layout import (
    BYTES_PER_KIB,
    META_ORDER,
    PRESET_KIB,
    RECORD_BYTES,
    STRUCT_ORDER,
    ZONE_ORDER,
    calculate_layout,
    calculate_two_level_layout,
)


class TwoLevelLayoutTests(unittest.TestCase):
    def test_outer_zone_budgets_sum_exactly_for_all_presets(self):
        for kib in PRESET_KIB:
            with self.subTest(kib=kib):
                result = calculate_layout(kib * BYTES_PER_KIB)
                self.assertEqual(sum(result.values()), kib * BYTES_PER_KIB)
                self.assertEqual(tuple(result), ZONE_ORDER)

    def test_inner_structures_sum_to_each_outer_zone(self):
        for kib in PRESET_KIB:
            with self.subTest(kib=kib):
                result = calculate_two_level_layout(kib * BYTES_PER_KIB)
                for zone in ZONE_ORDER:
                    self.assertEqual(
                        result["zones"][zone]["inner_assigned_bytes"],
                        result["zones"][zone]["assigned_bytes"],
                    )

    def test_every_assigned_byte_is_record_capacity_or_explicit_slack(self):
        for kib in PRESET_KIB:
            with self.subTest(kib=kib):
                result = calculate_two_level_layout(kib * BYTES_PER_KIB)
                for zone in ZONE_ORDER:
                    for struct in STRUCT_ORDER:
                        item = result["zones"][zone]["structures"][struct]
                        if struct == "meta":
                            for kind in META_ORDER:
                                rec = item["records"][kind]
                                self.assertEqual(
                                    rec["allocatable_bytes"] + rec["slack_bytes"],
                                    rec["assigned_bytes"],
                                )
                                self.assertEqual(
                                    rec["capacity_records"] * RECORD_BYTES[kind],
                                    rec["allocatable_bytes"],
                                )
                        else:
                            self.assertEqual(
                                item["allocatable_bytes"] + item["slack_bytes"],
                                item["assigned_bytes"],
                            )
                            self.assertEqual(
                                item["capacity_records"] * RECORD_BYTES[struct],
                                item["allocatable_bytes"],
                            )
                self.assertEqual(
                    result["allocatable_bytes"] + result["slack_bytes"],
                    kib * BYTES_PER_KIB,
                )

    def test_outer_and_inner_totals_reconcile(self):
        result = calculate_two_level_layout(128 * BYTES_PER_KIB)
        self.assertEqual(result["assigned_bytes"], result["capacity_bytes"])
        self.assertEqual(
            sum(z["assigned_bytes"] for z in result["zones"].values()),
            result["capacity_bytes"],
        )

    def test_rejects_invalid_capacities(self):
        for value in (True, 1.5, "1024"):
            with self.subTest(value=value):
                with self.assertRaises(TypeError):
                    calculate_two_level_layout(value)
        for value in (0, -1):
            with self.subTest(value=value):
                with self.assertRaises(ValueError):
                    calculate_two_level_layout(value)

    def test_cli_accepts_multiple_kib_values(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(main(["layout", "--kb", "32", "128", "512", "1024"]), 0)
        rendered = output.getvalue()
        for kib in PRESET_KIB:
            self.assertIn(f"CiderMem two-level layout: {kib} KiB", rendered)
            self.assertIn("OUTER TRUST/FUNCTION ZONES", rendered)
            self.assertIn("INNER STRUCTURE SUB-ARENAs".upper(), rendered)

    def test_cli_presets_remain_available(self):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(main(["layout", "--all"]), 0)
        for kib in PRESET_KIB:
            self.assertIn(f"{kib} KiB", output.getvalue())


if __name__ == "__main__":
    unittest.main()
