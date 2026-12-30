#!/usr/bin/env -S uv run --no-project
"""Says what a compiler takes time and memory for, when patterns are long or many.

tools/msvc_costs.py cl /nologo /std:c++20 /O2 /EHsc"""

import argparse
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import bombs

SIZE = 4000
TOP = "#include <notre.hpp>\n#include <string_view>\n"
HEAD = f"""{TOP}using namespace notre::detail;
constexpr int size = {SIZE};
constexpr char32_t letter[2]{{U'a', 0}};
"""
WINDOWS = os.name == "nt"
LIMIT = ["/constexpr:steps100000000", "/Bt+"] if WINDOWS else []
STEPS = {
    "nothing": "",
    "a workshop": "constexpr int f() { workshop<size> here{}; return here.result.count.nodes; }\nstatic_assert(f() == 0);",
    "a small workshop": "constexpr int f() { workshop<size, 1000, 100> here{}; return here.result.count.nodes; }\nstatic_assert(f() == 0);",
    "one letter is read": "static_assert(read<size>(letter, 1).count.nodes > 0);",
    "one letter, with little room": "static_assert(read<size, 1000, 100>(letter, 1).count.nodes > 0);",
    "the same as a constant": "constexpr auto c = read<size, 1000, 100>(letter, 1);\nstatic_assert(c.count.nodes > 0);",
}
D = "notre::detail::"
RE = "notre::regex_builder<p>::type"
TABLE = f"{D}pattern_of<{RE}>::table"
STAGES = {
    "the text": "static_assert(p.size() > 0);",
    "read": f"static_assert({D}text_reader<p>::pattern.count.nodes > 0);",
    "its table": f"static_assert({TABLE}.count.nodes > 0);",
    "search": "bool f(std::string_view s) { return bool(notre::search<p>(s)); }",
}


class Compiler:
    """Compiles many programs, some of them at once."""

    def __init__(self, command: list):
        self.command = command
        self.pool = ThreadPoolExecutor(os.cpu_count())

    def compile_one(self, code: str, include: Path) -> tuple:
        """Seconds, MB, whether it compiles, and what the compiler says."""
        command = [*self.command, *LIMIT, "-I", str(include), "-c", "one.cpp"]
        with tempfile.TemporaryDirectory() as folder, tempfile.TemporaryFile() as said:
            Path(folder, "one.cpp").write_text(code)
            process = subprocess.Popen(command, cwd=folder, stdout=said, stderr=said)
            seconds, memory = bombs.wait_for(process)
            said.seek(0)
            text = said.read().decode(errors="replace")
        return seconds, memory, process.returncode == 0, text

    def show(self, codes: dict, include: Path = bombs.INCLUDE, rounds: int = 0) -> None:
        """Compiles each of these, and prints a line for it."""
        all_found = list(
            self.pool.map(lambda code: self.compile_one(code, include), codes.values())
        )
        for name, (seconds, memory, works, text) in zip(codes, all_found):
            more = (memory - all_found[0][1]) * 1e6 / max(rounds, 1)
            each = f"{more:8.0f} bytes a round " if rounds else ""
            print(
                f"  {name:42} {seconds:6.1f} s {memory:5.0f} MB  {each}{split_of(text)}"
            )
            errors = [] if works else re.findall(r"^.*error.*$", text, re.MULTILINE)
            for line in errors[:3]:
                print(f"    FAILS: {line[:180]}")
        sys.stdout.flush()


def split_of(text: str) -> str:
    """How long the two halves of MSVC took."""
    halves = re.findall(r"time\(.*?(c1xx|c2)\.dll\)=([0-9.]+)s", text)
    return " ".join(f"{name} {float(time):.1f} s" for name, time in halves)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    compiler = Compiler(parser.parse_args().command)
    bombs.MAX_SECONDS = 150
    print(f"the arrays for a pattern of {SIZE} characters")
    compiler.show({name: HEAD + code for name, code in STEPS.items()}, rounds=SIZE)
    for name in ("a mix of 4,000 characters", "1,000 words"):
        pattern = re.search(r'R"~\((.*)\)~"', bombs.bombs()[name], re.DOTALL)[1]
        print(f"{name}, {len(pattern)} characters")
        text = f'{TOP}static constexpr ctll::fixed_string p = R"~({pattern})~";\n'
        codes = {stage: text + code for stage, code in STAGES.items()}
        compiler.show(codes, rounds=len(pattern))


if __name__ == "__main__":
    main()
