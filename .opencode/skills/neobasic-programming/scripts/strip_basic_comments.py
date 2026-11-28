#!/usr/bin/env python3
"""Remove NeoBasic comments before passing source to makebasic."""

import argparse
import sys
from pathlib import Path


def strip_comments(source: str) -> str:
    result = []
    for line in source.splitlines(keepends=True):
        if line.lstrip().startswith("#"):
            result.append(line)
            continue

        text = line.rstrip("\r\n")
        ending = line[len(text):]
        in_string = False
        for index, char in enumerate(text):
            if char == '"':
                in_string = not in_string
            elif not in_string and (char == "'" or text.startswith("//", index)):
                prefix = text[:index]
                # makebasic assigns a line number even to comment-only lines.
                if not prefix.strip() or prefix.strip().isdigit():
                    prefix += "//"
                line = prefix + ending
                break
        result.append(line)
    return "".join(result)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="NeoBasic source file")
    args = parser.parse_args()
    with args.source.open(encoding="utf-8", newline="") as source:
        sys.stdout.write(strip_comments(source.read()))


if __name__ == "__main__":
    main()
