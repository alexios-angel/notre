#!/usr/bin/env -S uv run --no-project
"""Compiles and runs all C++ in README.md, with the headers of single-header/.

What a program prints has to be what the README says: in the comments behind std::cout, or in the text block that
follows. Spaces and line ends don't count. A block without main() is put into one. A block that begins with
"// C++17" is compiled as that. The compiler is $CXX."""

import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOP = "".join(
    f"#include <{name}>\n"
    for name in ("notre-unicode.hpp", "iostream", "string", "vector")
)
BLOCK = re.compile(
    r"^```c\+\+\n(.*?)^```\n(?:\s*^```text\n(.*?)^```)?", re.DOTALL | re.MULTILINE
)


def problem_of(place: str, code: str, says: str) -> str:
    """What is wrong with a block, or nothing."""
    says = says or "\n".join(re.findall(r"std::cout.*;\s*// (.*)", code))
    if "int main" not in code:
        code = f"{TOP}using namespace std::literals;\nint main() {{\n{code}}}\n"
    with tempfile.TemporaryDirectory() as folder:
        source, program = Path(folder, "readme.cpp"), Path(folder, "readme")
        source.write_text(code, encoding="utf-8")
        standard = "17" if code.startswith("// C++17") else "20"
        command = [
            os.environ.get("CXX", "c++"),
            f"-std=c++{standard}",
            "-I",
            str(ROOT / "single-header"),
        ]
        done = subprocess.run(
            [*command, str(source), "-o", str(program)],
            check=False,
            capture_output=True,
            text=True,
        )
        if done.returncode:
            return f"{place} doesn't compile:\n{done.stderr[:3000]}"
        done = subprocess.run(
            [str(program)], check=False, capture_output=True, text=True
        )
    if done.returncode or done.stdout.split() != says.split():
        return f"{place} ends with {done.returncode} and prints:\n{done.stdout}instead of:\n{says}"
    return ""


def main() -> None:
    text = (ROOT / "README.md").read_text(encoding="utf-8")
    blocks = [
        (
            f"README.md:{text[: found.start()].count(chr(10)) + 1}",
            found[1],
            found[2] or "",
        )
        for found in BLOCK.finditer(text)
    ]
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        problems = [
            problem
            for problem in pool.map(lambda block: problem_of(*block), blocks)
            if problem
        ]
    print(
        "\n".join(
            [
                *problems,
                f"{len(blocks) - len(problems)} of {len(blocks)} programs in README.md do what it says",
            ]
        )
    )
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
