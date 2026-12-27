from __future__ import annotations

import re
import subprocess
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
PROHIBITED_SUFFIXES = {
    ".exe", ".dll", ".data", ".dict", ".dds", ".bik", ".xwb", ".xex",
    ".dmp", ".mdmp", ".sav", ".gpr", ".snapshot", ".bin", ".o",
}
MAX_FILE_SIZE = 10 * 1024 * 1024
LOCAL_PATH = re.compile(r"(?i)(?:[A-Z]:\\Users\\|" + "ChatGPT " + r"Projects\\)")


def tracked_files() -> list[Path]:
    result = subprocess.run(
        ["git", "ls-files", "-z"], cwd=ROOT, check=True, capture_output=True
    )
    return [ROOT / item.decode("utf-8") for item in result.stdout.split(b"\0") if item]


def main() -> int:
    failures: list[str] = []
    for path in tracked_files():
        relative = path.relative_to(ROOT)
        if path.suffix.lower() in PROHIBITED_SUFFIXES:
            failures.append(f"prohibited payload type: {relative}")
        if path.stat().st_size > MAX_FILE_SIZE:
            failures.append(f"file exceeds 10 MiB: {relative}")
        if path.suffix.lower() in {".md", ".py", ".ps1", ".js", ".cpp", ".h", ".ini"}:
            text = path.read_text(encoding="utf-8", errors="replace")
            if LOCAL_PATH.search(text):
                failures.append(f"personal/local absolute path: {relative}")
    if failures:
        print("Repository audit failed:")
        for failure in failures:
            print(f"- {failure}")
        return 1
    print(f"Repository audit passed: {len(tracked_files())} tracked files")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
