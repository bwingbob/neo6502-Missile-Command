#!/usr/bin/env python3
"""Strict NeoBasic source check before makebasic tokenisation.

makebasic.py is permissive: unrecognised statement words can become identifiers
and apostrophe comments become comment tokens, so a clean tokenisation is not
proof that the source is valid NeoBasic. This checker reports common dialect
mistakes plus statement-leading and function names absent from makebasic's
token table.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

from strip_basic_comments import strip_comments

DEFAULT_MAKEBASIC = Path("/home/bob/Documents/neo6502/makebasic.zip")
IDENT = r"[A-Za-z_][A-Za-z0-9_.$]*\$?"
IDENT_RE = re.compile(IDENT, re.I)
FUNC_CALL_RE = re.compile(rf"\b({IDENT})(?![A-Za-z0-9_.$])\s*\(", re.I)
ASSIGN_RE = re.compile(rf"\b({IDENT})(?![A-Za-z0-9_.$])\s*=(?!=)", re.I)
DIM_CALL_RE = re.compile(rf"\b({IDENT})(?![A-Za-z0-9_.$])\s*\(", re.I)

BANNED = [
    (
        re.compile(r"\bas\s+#\d+", re.I),
        "Visual Basic file I/O: use 'open input/output n,\"file\"'",
    ),
    (re.compile(r"\bget\s*#", re.I), "'get #n': use 'input #n,var'"),
    (re.compile(r"\bclose\s*#", re.I), "'close #n': use 'close n'"),
    (re.compile(r"\bfile\s*\(", re.I), "'file(...)': use 'exists(file$)'"),
    (re.compile(r"\binkey\s*\(", re.I), "'inkey(n)': use 'inkey$()' or 'key(n)'"),
    (re.compile(r"\bend\s+if\b", re.I), "'end if': use 'endif'"),
    (
        re.compile(r"\bprint\b[^:]*\bto\b", re.I),
        "'print ... to x,y': use 'cursor x,y: print ...' or 'text ... to x,y'",
    ),
    (
        re.compile(r"\b(goto|gosub)\s+[A-Za-z_]", re.I),
        "named GOTO/GOSUB: use CALL and structured IF",
    ),
    (
        re.compile(r"\bfor\b[^:]*\bstep\b", re.I),
        "FOR has no STEP: use TO or DOWNTO",
    ),
    (
        re.compile(
            r"\b(proc|call)\s+([A-Za-z_][A-Za-z0-9_.]*\$?)"
            r"(?![A-Za-z0-9_.$])\s*(?!\()",
            re.I,
        ),
        "procedure definitions and calls require ()",
    ),
    (
        re.compile(r"\b[A-Za-z_][A-Za-z0-9_.$]*\s*\[", re.I),
        "square-bracket indexing: NeoBasic arrays use ()",
    ),
]


def mask_strings(text: str) -> str:
    out: list[str] = []
    in_string = False
    for char in text:
        if char == '"':
            in_string = not in_string
            out.append(" ")
        elif in_string:
            out.append(" ")
        else:
            out.append(char)
    return "".join(out)


def statement_spans(masked: str):
    start = 0
    for index, char in enumerate(masked):
        if char == ":":
            yield start, index
            start = index + 1
    yield start, len(masked)


def strip_line_number(text: str) -> str:
    return re.sub(r"^\s*\d+\s*", "", text).strip()


def iter_statements(source: str):
    cleaned = strip_comments(source)
    for line_number, raw in enumerate(cleaned.splitlines(), 1):
        masked = mask_strings(raw)
        for start, end in statement_spans(masked):
            yield line_number, raw[start:end], masked[start:end]


def load_token_bases(makebasic: Path) -> set[str]:
    sys.path.insert(0, str(makebasic))
    try:
        from tokens import TokenSet
    finally:
        sys.path.pop(0)

    bases = set()
    for name in TokenSet().getAllTokenNames():
        name = name.lower()
        bases.add(name[:-1] if name.endswith("(") else name)
    return bases


def collect_declarations(statements) -> tuple[set[str], set[str], set[str]]:
    names: set[str] = set()
    arrays: set[str] = set()
    procs: set[str] = set()

    for _, _, masked in statements:
        statement = strip_line_number(masked)
        if not statement or statement.startswith("#"):
            continue

        proc = re.match(
            r"\bproc\s+([A-Za-z_][A-Za-z0-9_.]*\$?)(?![A-Za-z0-9_.$])",
            statement,
            re.I,
        )
        if proc:
            name = proc.group(1).lower()
            procs.add(name)
            names.add(name)
            params = re.search(
                r"\bproc\s+[A-Za-z_][A-Za-z0-9_.]*\$?\s*\(([^)]*)\)",
                statement,
                re.I,
            )
            if params:
                for param in re.findall(
                    r"(?:\bref\s+)?([A-Za-z_][A-Za-z0-9_.$]*\$?)",
                    params.group(1),
                    re.I,
                ):
                    names.add(param.lower())

        if re.match(r"\bdim\b", statement, re.I):
            for match in DIM_CALL_RE.finditer(statement):
                name = match.group(1).lower()
                arrays.add(name)
                names.add(name)

        if re.match(r"\blocal\b", statement, re.I):
            for match in IDENT_RE.finditer(statement):
                name = match.group(0).lower()
                if name != "local":
                    names.add(name)

        for match in ASSIGN_RE.finditer(statement):
            names.add(match.group(1).lower())

    return names, arrays, procs


def check_source(source: str, makebasic: Path) -> list[tuple[int, str]]:
    statements = list(iter_statements(source))
    names, arrays, procs = collect_declarations(statements)
    known = load_token_bases(makebasic) | names | arrays | procs
    findings: set[tuple[int, str]] = set()

    for line_number, _, masked in statements:
        statement = strip_line_number(masked)
        if not statement or statement.startswith("#"):
            continue

        for pattern, message in BANNED:
            if pattern.search(statement):
                findings.add((line_number, message))

        lead = re.match(rf"({IDENT})(?![A-Za-z0-9_.$])", statement, re.I)
        if lead:
            name = lead.group(1).lower()
            rest = statement[lead.end():]
            if name not in known and not rest.lstrip().startswith("="):
                findings.add(
                    (line_number, f"unknown statement keyword '{lead.group(1)}'")
                )

        for match in FUNC_CALL_RE.finditer(statement):
            name = match.group(1).lower()
            if name not in known:
                findings.add(
                    (line_number, f"unknown function/array call '{match.group(1)}(...)'")
                )

    return sorted(findings)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="NeoBasic .bsc source file")
    parser.add_argument(
        "--makebasic",
        type=Path,
        default=DEFAULT_MAKEBASIC,
        help="makebasic.zip used to load the authoritative token table",
    )
    args = parser.parse_args()

    source = args.source.read_text(encoding="utf-8", errors="replace")
    findings = check_source(source, args.makebasic)
    if not findings:
        print(f"OK: {args.source}")
        return 0

    for line_number, message in findings:
        print(f"{args.source}:{line_number}: {message}", file=sys.stderr)
    print(f"{len(findings)} issue(s) found", file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
