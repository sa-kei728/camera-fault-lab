"""Check the style, the complexity, and the types of the code.

Run scripts/build.py on Linux first: clang-tidy needs the list of commands that
it leaves behind. The packages are in requirements-lint.txt.
"""

import subprocess
import sys
from pathlib import Path

import build

CPP_DIRS = ("src", "tests")


def tool(name: str) -> str:
    """Return the path of a tool that pip installed next to this Python."""
    path = Path(sys.executable).with_name(name)
    if not path.exists():
        sys.exit(f"{name} is missing. Install requirements-lint.txt first.")
    return str(path)


def cpp_files(pattern: str) -> list[str]:
    return sorted(
        str(path)
        for folder in CPP_DIRS
        for path in (build.ROOT / folder).rglob(pattern)
    )


def main() -> None:
    if not (build.BUILD_DIR / "compile_commands.json").exists():
        sys.exit("Run scripts/build.py on Linux first.")
    sources = cpp_files("*.cpp")
    commands = [
        [tool("ruff"), "check"],
        [tool("ruff"), "format", "--diff"],
        [tool("mypy")],
        [tool("clang-format"), "--dry-run", "-Werror", *sources, *cpp_files("*.h")],
        [tool("clang-tidy"), "--quiet", "-p", str(build.BUILD_DIR), *sources],
    ]
    # Run all of them, so that one failure does not hide another.
    codes = [
        subprocess.run(command, cwd=build.ROOT, check=False).returncode
        for command in commands
    ]
    if any(codes):
        sys.exit("The code has problems.")
    print("The code is fine.")


if __name__ == "__main__":
    main()
