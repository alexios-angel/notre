#!/usr/bin/env -S uv run --no-project
"""Says what a compiler takes time and memory for, when patterns are long or many.

tools/msvc_costs.py cl /nologo /std:c++20 /O2 /EHsc"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import bombs

LENGTH = 4000
HEAD = "#include <notre.hpp>\n#include <string_view>\n"
WINDOWS = os.name == "nt"
LIMIT = ["/constexpr:steps100000000", "/Bt+"] if WINDOWS else []
UNITS = ["a", "-", "a|", "a+", "(a)", "(?:a)", "[a]", "[c-e]", ".", r"\d", "x{2}"]
D = "notre::detail::"
RE = "notre::regex_builder<p>::type"
TABLE = f"{D}pattern_of<{RE}>::table"
READ = f"static_assert({D}text_reader<p>::pattern.count.nodes > 0);"
STAGES = {
    "the text": "static_assert(p.size() > 0);",
    "read": READ,
    "its table": f"static_assert({TABLE}.count.nodes > 0);",
    "starts_with": "bool f(std::string_view s) { return bool(notre::starts_with<p>(s)); }",
    "search": "bool f(std::string_view s) { return bool(notre::search<p>(s)); }",
}
SLOW = [
    "a mix of 400 characters",
    "repeats in repeats, 12 deep",
    "26 look-aheads",
    "100 ordinary patterns",
]
FORCED = ("NOTRE_PART", "NOTRE_FORCE_INLINE")
LEAVES = [
    ("scanner.hpp", *FORCED),
    ("byte_test.hpp", *FORCED),
    ("state.hpp", *FORCED),
]
SIMPLE = [("simple_parts.hpp", *FORCED)]
FLAT = [
    (
        "compiled.hpp",
        "private:\n  template <int I> using test_of",
        "  NOTRE_FLATTEN bool match_at_once(spot &at) const { return match(at); }\n"
        "private:\n  template <int I> using test_of",
    ),
    (
        "matching.hpp",
        "compiled<pattern::table, Mode, What == goal::match, Text>{simple}.match(",
        "match_well<pattern::table.count.nodes <= 40>("
        "compiled<pattern::table, Mode, What == goal::match, Text>{simple},",
    ),
    (
        "matching.hpp",
        "/// Matches with compiled code.",
        "template <bool IsShort, typename All, typename Spot>\n"
        "NOTRE_FORCE_INLINE bool match_well(const All &all, Spot &at) {\n"
        "  if constexpr (IsShort) { return all.match_at_once(at); }\n"
        "  else { return all.match(at); }\n"
        "}\n",
    ),
]
WAYS = {
    "as it is": [],
    "leaves are forced": LEAVES,
    "leaves and simple parts are forced": LEAVES + SIMPLE,
    "short matches are flat": FLAT,
    "leaves are forced, short matches are flat": LEAVES + FLAT,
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

    def run_benchmark(self, include: Path, program: Path) -> str:
        source = Path(__file__).with_name("speed.cpp")
        out = [f"/Fe{program}"] if WINDOWS else ["-o", str(program)]
        command = [*self.command, "-I", str(include), str(source), *out]
        done = subprocess.run(
            command, capture_output=True, text=True, cwd=program.parent
        )
        if done.returncode == 0:
            done = subprocess.run([str(program)], capture_output=True, text=True)
        return done.stdout[-2000:]


def split_of(text: str) -> str:
    """How long the two halves of MSVC took."""
    halves = re.findall(r"time\(.*?(c1xx|c2)\.dll\)=([0-9.]+)s", text)
    return " ".join(f"{name} {float(time):.1f} s" for name, time in halves)


def with_changes(changes: list, to: Path) -> Path:
    """A copy of the headers with these changes."""
    shutil.copytree(bombs.INCLUDE, to)
    for name, old, new in changes:
        path = to / "notre" / name
        text = path.read_text()
        assert old in text, (name, old)
        path.write_text(text.replace(old, new))
    return to


def declare(pattern: str) -> str:
    return f'{HEAD}static constexpr ctll::fixed_string p = R"~({pattern})~";\n'


def measure_units(compiler: Compiler) -> None:
    print(f"what the reader takes for {LENGTH} characters of one kind")
    codes = {"only the text": declare("a" * LENGTH) + STAGES["the text"]}
    for unit in UNITS:
        codes[unit] = declare(unit * (LENGTH // len(unit))) + READ
    compiler.show(codes, rounds=LENGTH)


def measure_stages(compiler: Compiler, name: str, pattern: str) -> None:
    print(f"{name}, {len(pattern)} characters")
    head = declare(pattern)
    compiler.show({stage: head + code for stage, code in STAGES.items()})


def get_programs() -> dict:
    """The slow ones, and one that matches where another one searches."""
    codes = {name: HEAD + bombs.bombs()[name] for name in SLOW}
    ordinary = codes[SLOW[-1]].replace("notre::search<", "notre::match<")
    return {**codes, "100 ordinary patterns, only matched": ordinary}


def measure_ways(compiler: Compiler, folder: Path) -> None:
    for number, (name, changes) in enumerate(WAYS.items()):
        print(name)
        include = with_changes(changes, folder / str(number))
        compiler.show(get_programs(), include)
        print(
            compiler.run_benchmark(include, folder / f"speed{number}.exe"), flush=True
        )


def show_profile(compiler: Compiler) -> None:
    """What the two halves of MSVC say about the ordinary patterns."""
    command = compiler.command
    compiler.command = [*command, "/d2cgsummary", "/d1reportTime"]
    *_, text = compiler.compile_one(get_programs()[SLOW[-1]], bombs.INCLUDE)
    compiler.command = command
    print(text[text.find("Code Generation Summary") :][:6000])
    found = re.findall(r"^\s*(.+): ([0-9.]+)s$", text, re.MULTILINE)
    for name, time in sorted(found, key=lambda one: -float(one[1]))[:60]:
        print(f"{float(time):8.3f} s {name[:230]}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    compiler = Compiler(parser.parse_args().command)
    bombs.MAX_SECONDS = 150
    measure_units(compiler)
    words = "|".join(
        "".join(chr(97 + i // 26**k % 26) for k in range(3)) + f"word{i}"
        for i in range(1000)
    )
    measure_stages(compiler, "a mix", "ab[c-e]x+(?:fg|h)" * 235)
    measure_stages(compiler, "words", words)
    with tempfile.TemporaryDirectory() as folder:
        measure_ways(compiler, Path(folder))
    if WINDOWS:
        show_profile(compiler)


if __name__ == "__main__":
    main()
