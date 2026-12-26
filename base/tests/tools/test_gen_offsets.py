import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))

import gen_offsets  # noqa: E402


def base_file(**groups):
    return {
        "title_ids": ["AAAA00001"],
        "image_base": "0x400000",
        "natives": {"player_handle": {"uid": "0x12", "address": "0x401000"}},
        **groups,
    }


class GenOffsets(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        (self.root / "base").mkdir()
        (self.root / "menu").mkdir()

    def write(self, area, version, data):
        (self.root / area / f"{version}.json").write_text(json.dumps(data))

    def read(self):
        return gen_offsets.read(self.root / "base", self.root / "menu")

    def assert_fails(self, text):
        with self.assertRaises(gen_offsets.OffsetsError) as caught:
            self.read()
        self.assertIn(text, str(caught.exception))

    def test_names_and_numbers(self):
        self.write("base", "01.003.001", base_file(values={"size": 24}))
        self.write("menu", "01.003.001", {"addresses": {"wanted": "0x500000"}})
        base, entries, warnings = self.read()
        self.assertEqual(
            [e.full_name for e in entries],
            ["ol::natives::playerHandle", "ol::values::size", "menu::addresses::wanted"],
        )
        self.assertEqual(warnings, [])
        ids = gen_offsets.ids_header(entries)
        self.assertIn("inline constexpr ol::AddressId wanted = {{3}};", ids)
        self.assertIn("inline constexpr uint32_t offsetCount = 4;", ids)
        builds = gen_offsets.builds_header(base, entries)
        self.assertIn("0x18ULL, /* ol::values::size */", builds)
        self.assertIn('{"ol::natives::playerHandle", OffsetKind::Native, 0x12ULL}', builds)

    def test_base_address_not_known_for_a_version(self):
        self.write("base", "01.002.001", base_file(addresses={"sign": None}))
        self.write("base", "01.003.001", base_file(addresses={"sign": "0x500000"}))
        base, entries, warnings = self.read()
        self.assertEqual(warnings, [])
        builds = gen_offsets.builds_header(base, entries)
        self.assertIn("unknownOffset, /* ol::addresses::sign */", builds)
        self.assertIn("0x500000ULL, /* ol::addresses::sign */", builds)

    def test_menu_entry_missing_from_a_version(self):
        self.write("base", "01.002.001", base_file())
        self.write("base", "01.003.001", base_file())
        self.write("menu", "01.003.001", {"addresses": {"wanted": "0x500000"}})
        base, entries, warnings = self.read()
        self.assertEqual(len(warnings), 1)
        self.assertIn("01.002.001: menu::addresses::wanted", warnings[0])
        self.assertIn(
            "unknownOffset, /* menu::addresses::wanted */", gen_offsets.builds_header(base, entries)
        )

    def test_menu_native_without_a_known_uid(self):
        self.write("base", "01.003.001", base_file())
        self.write("menu", "01.003.001", {"natives": {"mark": {"uid": None, "address": "0x500000"}}})
        base, entries, _ = self.read()
        builds = gen_offsets.builds_header(base, entries)
        self.assertIn('{"menu::natives::mark", OffsetKind::Native, 0x0ULL}', builds)
        self.assertIn("0x500000ULL, /* menu::natives::mark */", builds)
        self.write("menu", "01.003.001", {"natives": {"mark": {"address": "0x500000"}}})
        self.assert_fails("needs its uid")

    def test_mistakes_are_explained(self):
        self.write("base", "01.002.001", base_file(addresses={"ped": "0x1"}))
        self.write("base", "01.003.001", base_file())
        self.assert_fails("base/offsets/01.003.001.json: missing ol::addresses::ped")

        self.write("base", "01.003.001", base_file(addresses={"ped": "oops"}))
        self.assert_fails("ped: 'oops' is not a number")

        self.write("base", "01.003.001", base_file(addresses={"ped": "0x2"}))
        self.write("menu", "01.004.000", {})
        self.assert_fails("does not support this version")

    def test_native_uids(self):
        self.write("base", "01.003.001", base_file())
        self.write("menu", "01.003.001", {"natives": {"heal": "0x500000"}})
        self.assert_fails("heal: a native needs its uid")

        other = base_file()
        other["natives"]["player_handle"]["uid"] = "0x13"
        self.write("base", "01.004.000", other)
        self.assert_fails("the uid differs between game versions")

    def test_file_names(self):
        self.write("base", "1.3", base_file())
        self.assert_fails("name it after the game version")

    def test_command_reports_errors(self):
        done = subprocess.run(
            [
                sys.executable,
                TOOLS / "gen_offsets.py",
                *("--base", self.root / "base"),
                *("--menu", self.root / "menu"),
                *("--out", self.root / "out"),
            ],
            capture_output=True,
            text=True,
            check=False,
        )
        self.assertNotEqual(done.returncode, 0)
        self.assertIn("no offsets files", done.stderr)


if __name__ == "__main__":
    unittest.main()
