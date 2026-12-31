"""The build rules of TRACE: a build with it is kept apart from a usual one, and is never a release."""

import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


def plan(*words):
    """What make would do, without doing it."""
    return subprocess.run(["make", "-n", *words], cwd=ROOT, capture_output=True, text=True, check=False)


class TraceBuild(unittest.TestCase):
    def test_has_a_folder_of_its_own(self):
        text = plan("TRACE=2", "image").stdout
        self.assertIn("-DOL_TRACE=2", text)
        self.assertIn("build-trace/core/", text)
        self.assertNotIn(" build/core/", text)

    def test_a_usual_build_has_nothing_of_it(self):
        for words in (["image"], ["TRACE=0", "image"], ["TRACE=", "image"]):
            text = plan(*words).stdout
            self.assertNotIn("OL_TRACE", text, words)
            self.assertNotIn("build-trace", text, words)
            self.assertIn(" build/core/", text, words)

    def test_other_flags_build_the_core_again(self):
        # Also in a folder that BUILD names, where a build with TRACE may have been before.
        rules = plan("-p", "BUILD=somewhere", "image").stdout
        self.assertRegex(rules, r"(?m)^somewhere/core/base/core/src/trace\.o:.* somewhere/core\.flags")
        self.assertIn("somewhere/core.flags: FORCE", rules)

    def test_is_never_a_release(self):
        refused = plan("TRACE=1", "release")
        self.assertNotEqual(refused.returncode, 0)
        self.assertIn("not for a release", refused.stderr)
        self.assertEqual(plan("TRACE=0", "release").returncode, 0)

    def test_the_build_id_tells_it(self):
        self.assertRegex(plan("TRACE=1", "image").stdout, r"gen_build\.py --commit '[^']*-trace'")
        self.assertNotRegex(plan("TRACE=0", "image").stdout, r"gen_build\.py --commit '[^']*-trace'")


if __name__ == "__main__":
    unittest.main()
