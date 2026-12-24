#!/usr/bin/env python3
"""Collects the C++ examples of the documentation in one file, to check that they compile.

Every block that starts with ```cpp counts, and has a namespace of its own. One for a test starts with
```cpp test and is left out, because it needs the fake game. The compiler reports mistakes at their line in
the documentation.
"""

import argparse
import re
import sys
from pathlib import Path

START = "```cpp"
END = "```"
HEADER = '#include "ol/ol.hpp"\n\nusing namespace ol;\n'


def examples(text):
    """Yields the number of the first line and the code of each example."""
    first = None
    lines = []
    for number, line in enumerate(text.splitlines(), start=1):
        if first is None and line.strip() == START:
            first = number + 1
            lines = []
        elif first is not None and line.strip() == END:
            yield first, "\n".join(lines)
            first = None
        elif first is not None:
            lines.append(line)
    if first is not None:
        raise ValueError(f"the example at line {first} does not end")


def collect(paths):
    parts = [HEADER]
    for path in paths:
        page = re.sub(r"\W", "_", path.stem)
        for first, code in examples(path.read_text(encoding="utf-8")):
            parts.append(f'namespace {page}_{first} {{\n#line {first} "{path}"\n{code}\n}}\n')
    return "\n".join(parts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pages", nargs="+", type=Path)
    parser.add_argument("--out", required=True, type=Path)
    options = parser.parse_args()
    try:
        options.out.write_text(collect(options.pages), encoding="utf-8")
    except ValueError as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
