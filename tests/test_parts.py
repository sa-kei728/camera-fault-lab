"""Test the video of parts in samples/, and the application that judges them."""

import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from settings_file import use_settings

SAMPLES = Path(__file__).resolve().parent.parent / "samples"
TIMEOUT_SECONDS = 60
PARTS = 10
BAD = [23, 55]
# Each computer has to make these bytes. When the video has to change, look at
# it, and at what the application says about it, before you change this.
HASHES = {
    "answers.json": "79675f145ae8f667cb53c3a4ba86f35032e4b7f2a8d4de8103872160a0dfb7a5",
    "faults.yaml": "9bc2e986506bdb1a1c3c402d52dbaf532d276690521668893a9d06758ed6fe3e",
    "normal.yaml": "969e030194c85c5136571d5cdd9518d7f9e57fc8848e1c8f99471de5cc87960c",
    "parts.y4m": "f9cf809f1778c959bc3ec9f83ad3eb4f1330c28681bb8d29668daea672477c8d",
}


def run_sample(name: str, *arguments: str) -> tuple[int, str]:
    """Return the exit code of a sample, and what it printed."""
    result = subprocess.run(
        [sys.executable, "-X", "utf8", str(SAMPLES / name), *arguments],
        check=False,
        capture_output=True,
        encoding="utf-8",
        timeout=TIMEOUT_SECONDS,
    )
    assert not result.stderr, result.stderr
    return result.returncode, result.stdout


def check_same_bytes(first: Path, second: Path) -> None:
    """Expect the same files from two runs, and on each computer."""
    for folder in (first, second):
        code, output = run_sample("make_parts.py", str(folder))
        assert code == 0, output
    names = sorted(HASHES)
    assert sorted(file.name for file in first.iterdir()) == names
    for name in names:
        content = (first / name).read_bytes()
        assert content == (second / name).read_bytes(), name
        assert hashlib.sha256(content).hexdigest() == HASHES[name], name


def judge(producer: str, folder: Path, settings: str) -> tuple[int, list[str]]:
    """Return the exit code of the application, and its lines."""
    with use_settings(folder / settings):
        code, output = run_sample(
            "judge_parts.py", producer, str(folder / "answers.json")
        )
    return code, output.splitlines()


def check_right_results(producer: str, folder: Path) -> None:
    """Expect the right answers when the camera has no failures."""
    answers = json.loads((folder / "answers.json").read_text(encoding="utf-8"))
    bad = [part["image"] for part in answers["parts"] if not part["good"]]
    assert (len(answers["parts"]), bad) == (PARTS, BAD), answers
    assert judge(producer, folder, "normal.yaml") == (
        0,
        [
            f"部品 {PARTS}個、うち不良 {len(BAD)}個",
            "すべて正解と一致しました。",
        ],
    )


def check_wrong_results(producer: str, folder: Path) -> None:
    """Expect that only the two parts with a failure differ from the answers."""
    assert judge(producer, folder, "faults.yaml") == (
        1,
        [
            f"部品 {PARTS - 2}個、うち不良 {len(BAD) - 1}個",
            "違い: 番号 31 の部品。正解は良品、アプリの結果は見ていない",
            "違い: 番号 55 の部品。正解は不良、アプリの結果は見ていない",
        ],
    )


def main() -> None:
    producer = str(Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as parent:
        folder = Path(parent) / "first"
        check_same_bytes(folder, Path(parent) / "second")
        check_right_results(producer, folder)
        check_wrong_results(producer, folder)
    print("Only the two failures change what the application says about the parts.")


if __name__ == "__main__":
    main()
