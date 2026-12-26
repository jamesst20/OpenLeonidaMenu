import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))

import doc_examples  # noqa: E402

PAGE = """# Page

```cpp
int one;
```

```
not code
```

```cpp
int two;
int three;
```
"""


class DocExamples(unittest.TestCase):
    def test_finds_the_examples_and_their_lines(self):
        found = list(doc_examples.examples(PAGE))
        self.assertEqual(found, [(4, "int one;"), (12, "int two;\nint three;")])

    def test_reports_an_example_that_does_not_end(self):
        with self.assertRaises(ValueError):
            list(doc_examples.examples("```cpp\nint one;\n"))

    def test_points_the_compiler_to_the_page(self):
        with tempfile.TemporaryDirectory() as folder:
            page = Path(folder) / "my-page.md"
            page.write_text(PAGE)
            text = doc_examples.collect([page])
        self.assertIn(f'namespace my_page_4 {{\n#line 4 "{page}"\nint one;\n}}', text)


if __name__ == "__main__":
    unittest.main()
