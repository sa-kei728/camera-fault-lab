"""Test that docs/interfaces/camera.md names the same things as the code."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOCUMENTS = (
    ROOT / "docs" / "interfaces" / "camera.md",
    ROOT / "docs" / "ja" / "interfaces" / "camera.md",
)


def names_in_code(path: str, pattern: str) -> set[str]:
    names = set(re.findall(pattern, (ROOT / path).read_text(encoding="utf-8")))
    assert names, path
    return names


def main() -> None:
    features = names_in_code(
        "src/camera/description.cpp",
        r'add_(?:integer|float|enumeration|command|string|size)\(xml,\s*\{?"(\w+)"',
    )
    missing_functions = names_in_code(
        "src/gentl/not_implemented.cpp", r"GenTL::(\w+)\("
    )
    names = names_in_code("src/camera/camera.h", r'k(?:Vendor|Model) = "([^"]+)"')
    for document in DOCUMENTS:
        text = document.read_text(encoding="utf-8")
        assert all(f"`{name}`" in text for name in names), names
        assert set(re.findall(r"^\| `(\w+)`", text, re.MULTILINE)) == features
        assert set(re.findall(r"^- `(\w+)`$", text, re.MULTILINE)) == missing_functions
    print("The documents name the same features and functions as the code.")


if __name__ == "__main__":
    main()
