import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

HERE = Path(__file__).resolve().parent
TABLE_DIR = HERE.parent
sys.path.insert(0, str(TABLE_DIR))
from generate_skk import dictionary_table, input_tables, load_dictionary


class NativeSKKTest(unittest.TestCase):
    def test_unicode_is_opt_in(self):
        makefile = """include rules.mk
features:
	@echo $(UNICODE_ENABLE) $(SRC)
"""
        for flags, native in (([], False), (["SKK_NATIVE_ENABLE=yes"], True)):
            with self.subTest(native=native):
                features = subprocess.check_output(
                    ["make", "-s", "-f", "-", "features", "MINE_SKK_ENABLE=yes", *flags],
                    cwd=TABLE_DIR.parent, input=makefile, text=True,
                ).split()
                self.assertIn("vnoiram_skk.c", features)
                self.assertEqual("yes" in features, native)
                self.assertEqual("vnoiram_skk_native.c" in features, native)
                self.assertEqual("vnoiram_skk_native_unicode.c" in features, native)

    def test_checked_in_tables_match_xml(self):
        config = next((
            parent / "skk-azik-qmk/config.xml"
            for parent in TABLE_DIR.parents
            if (parent / "skk-azik-qmk/config.xml").is_file()
        ), None)
        if config is None:
            self.skipTest("workspace config.xml is unavailable")
        self.assertEqual(input_tables(config), (TABLE_DIR / "skk_native_tables.h").read_text(encoding="utf-8"))
        self.assertEqual(input_tables(config).split("kana_rules[] = {")[1].split("};", 1)[0].count("    {"), 607)

    def test_dictionary_and_firmware_state_machine(self):
        with TemporaryDirectory() as temp:
            temp = Path(temp)
            first = temp / "first"
            first.write_text(
                ';; okuri-ari entries.\nかk /書/[く/描/]/\n'
                ';; okuri-nasi entries.\nか /科;教科/蚊/\nabc /英字/\n',
                encoding="euc_jp",
            )
            second = temp / "second"
            second.write_text('か /蚊/架/(concat "dummy")/\n', encoding="utf-8")
            self.assertEqual(load_dictionary([first, second]), {
                "かk": ["書"], "か": ["科", "蚊", "架"], "abc": ["英字"],
            })
            header = temp / "dictionary.h"
            header.write_text(dictionary_table([first, second]), encoding="utf-8")
            binary = temp / "test_skk"
            subprocess.run([
                os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
                f"-I{TABLE_DIR.parent}", f"-I{HERE}", '-DQMK_KEYBOARD_H="qmk_stub.h"',
                f"-DSKK_NATIVE_DICTIONARY={header}", str(TABLE_DIR.parent / "vnoiram_skk_native.c"),
                str(HERE / "test_skk.c"), "-o", str(binary),
            ], check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
