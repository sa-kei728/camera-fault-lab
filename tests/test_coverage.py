"""Test that docs/coverage.md has each requirement, and names tests that exist."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REQUIREMENTS = ROOT / "docs" / "requirements.md"
TABLES = (ROOT / "docs" / "coverage.md", ROOT / "docs" / "ja" / "coverage.md")
ROW = re.compile(r"^\| ([A-Z]{3}-\d{2}) \|(.*)\|$", re.MULTILINE)
FUNCTION = re.compile(r"(?:void|def) ((?:test|check)_\w+)\(")
NAME = re.compile(r"`((?:test|check)_\w+)`")
FILE = re.compile(r"`(test_\w+\.py)`")


def main() -> None:
    required = [row[0] for row in ROW.findall(REQUIREMENTS.read_text("utf-8"))]
    assert required
    tests = [path for path in (ROOT / "tests").iterdir() if path.is_file()]
    files = {path.name for path in tests}
    functions = {
        name for path in tests for name in FUNCTION.findall(path.read_text("utf-8"))
    }
    for table in TABLES:
        text = table.read_text("utf-8")
        rows = ROW.findall(text)
        assert [row[0] for row in rows] == required, table
        assert all(cell.strip() for row in rows for cell in row[1].split("|")), table
        missing = set(NAME.findall(text)) - functions | set(FILE.findall(text)) - files
        assert not missing, (table, missing)
    print(f"The documents name tests or issues for {len(required)} requirements.")


if __name__ == "__main__":
    main()
