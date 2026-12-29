import sys
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))

import payload_source  # noqa: E402

SUM = "9e" * 32


def release(version, players=True, **changes):
    tag = f"v{version}-menu" if players else f"v{version}"
    file = f"Menu-v{version}-125db7b1.elf" if players else f"Menu-v{version}-62d6027f-base.elf"
    result = {
        "tag_name": tag,
        "name": f"v{version} - " + ("Full menu (for players)" if players else "Base (for developers)"),
        "draft": False,
        "prerelease": False,
        "published_at": "2026-12-28T21:56:42Z",
        "assets": [
            {"name": file, "browser_download_url": f"https://x/{tag}/{file}", "digest": f"sha256:{SUM}"}
        ],
    }
    result.update(changes)
    return result


def chosen(*releases):
    found = payload_source.newest(list(releases))
    return found and found["tag_name"]


class PayloadSource(unittest.TestCase):
    def test_never_offers_the_base(self):
        self.assertEqual(chosen(release("0.7.0", players=False), release("0.6.1")), "v0.6.1-menu")
        self.assertIsNone(chosen(release("0.7.0", players=False)))
        self.assertIsNone(chosen(release("0.7.0", name="v0.7.0"), release("0.6.1", name=None)))

    def test_takes_the_highest_version(self):
        self.assertEqual(chosen(release("0.9.0"), release("0.10.0"), release("0.9.1")), "v0.10.0-menu")

    def test_leaves_out_drafts_and_pre_releases(self):
        releases = [release("0.9.0", draft=True), release("0.8.0", prerelease=True), release("0.7.0")]
        self.assertEqual(chosen(*releases), "v0.7.0-menu")

    def test_describes_the_file(self):
        payload = payload_source.source(release("0.6.1"), "Owner/Menu")["payloads"][0]
        self.assertEqual(payload["id"], "menu")
        self.assertEqual(payload["version"], "v0.6.1")
        self.assertEqual(payload["filename"], "Menu-v0.6.1-125db7b1.elf")
        self.assertEqual(payload["url"], "https://x/v0.6.1-menu/Menu-v0.6.1-125db7b1.elf")
        self.assertEqual(payload["checksum"], SUM)
        self.assertEqual(payload["last_update"], "2026-12-28")

    def test_refuses_a_release_without_the_menu(self):
        base = release("0.6.1", players=False)["assets"]
        menu = release("0.6.1")["assets"]
        for assets in ([], base, menu * 2, [{**menu[0], "digest": None}]):
            with self.assertRaises(ValueError):
                payload_source.source(release("0.6.1", assets=assets), "Owner/Menu")
        self.assertTrue(payload_source.source(release("0.6.1", assets=base + menu), "Owner/Menu"))


if __name__ == "__main__":
    unittest.main()
