import sys
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))

import embed_images  # noqa: E402

PALETTE = embed_images.COLORS * 3


def shown(data):
    """The RGB pixels that the menu makes of it."""
    return b"".join(data[number * 3 : number * 3 + 3] for number in data[PALETTE:])


class EmbedImages(unittest.TestCase):
    def test_keeps_a_picture_with_few_colours_as_it_is(self):
        rgb = bytes([255, 0, 0, 0, 255, 0, 0, 0, 255, 10, 20, 30])
        data = embed_images.with_palette(2, 2, rgb)
        self.assertEqual(len(data), PALETTE + 4)
        self.assertEqual(shown(data), rgb)

    def test_keeps_the_colours_of_a_sky(self):
        size = 64
        rgb = bytes(part for y in range(size) for x in range(size) for part in (x * 4, y * 4, 128))
        result = shown(embed_images.with_palette(size, size, rgb))
        for part in range(3):
            before, after = sum(rgb[part::3]), sum(result[part::3])
            self.assertLess(abs(before - after) / (size * size), 1)
        self.assertLess(max(abs(a - b) for a, b in zip(rgb, result)), 32)


if __name__ == "__main__":
    unittest.main()
