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
HEAD = f"""#include <notre.hpp>
#include <string_view>
using namespace notre::detail;
constexpr int size = {SIZE};
constexpr char32_t letter[2]{{U'a', 0}};
"""
WINDOWS = os.name == "nt"
LIMIT = ["/constexpr:steps100000000", "/Bt+"] if WINDOWS else []
READS = "".join(f"static_assert(c.count.nodes != -{i});\n" for i in range(1, 11))
FLAT = """
struct flat { int nodes[7 * (3 * size + 8)]; int units[size + 8]; int items[5 * (size + 8)]; int sets[4 * (size + 8)]; int groups[size + 8]; part_counts count; };
struct flat_shop { flat result{}; int open[13 * (size + 8)]{}; int references[2 * (size + 8)]{}; int names[2 * (size + 8)]{}; };
constexpr flat make() { flat_shop here; return here.result; }
"""
SMALL = "struct plain { int k, t, m, a, b, f, n; };\n"
STEPS = {
    "nothing": "",
    "a reading": "constexpr int f() { reading<size> all{}; return all.count.nodes; }\nstatic_assert(f() == 0);",
    "a workshop": "constexpr int f() { workshop<size> here; return here.result.count.nodes; }\nstatic_assert(f() == 0);",
    "its result is returned": "constexpr reading<size> make() { workshop<size> here; return here.result; }\nstatic_assert(make().count.nodes == 0);",
    "that is a constant": "constexpr reading<size> make() { workshop<size> here; return here.result; }\nconstexpr auto c = make();\nstatic_assert(c.count.nodes == 0);",
    "the constant is read ten times more": "constexpr reading<size> make() { workshop<size> here; return here.result; }\nconstexpr auto c = make();\n"
    + READS,
    "one letter is read": "static_assert(read<size>(letter, 1).count.nodes > 0);",
    "one letter, as a constant": "constexpr auto c = read<size>(letter, 1);\nstatic_assert(c.count.nodes > 0);",
    "all numbers are in flat arrays": FLAT + "static_assert(make().count.nodes == 0);",
    "flat arrays, as a constant": FLAT + "constexpr auto c = make();\n" + READS,
    "12,008 nodes": "constexpr int f() { node all[12008]{}; return all[1].a; }\nstatic_assert(f() == 0);",
    "12,008 structs with 7 ints": SMALL
    + "constexpr int f() { plain all[12008]{}; return all[1].a; }\nstatic_assert(f() == 0);",
    "4,008 items": "constexpr int f() { set_item all[4008]{}; return all[1].negative; }\nstatic_assert(f() == 0);",
    "4,008 sets": "constexpr int f() { char_set all[4008]{}; return all[1].first; }\nstatic_assert(f() == 0);",
    "4,008 groups": "constexpr int f() { open_group all[4008]{}; return all[1].a; }\nstatic_assert(f() == 0);",
    "4,008 names": "constexpr int f() { known_name all[4008]{}; return all[1].text; }\nstatic_assert(f() == 0);",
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


if __name__ == "__main__":
    main()
