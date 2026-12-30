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

ROUNDS = 50
HEAD = "#include <notre.hpp>\n#include <string_view>\n"
WINDOWS = os.name == "nt"
LIMIT = ["/constexpr:steps100000000", "/Bt+"] if WINDOWS else []
BIG = """struct big { int a[20000]; int n; constexpr void set(int i) { n = i; } constexpr int get() const { return n; } };
struct outer { big b; int m; };
struct arrays { int *a; int n; };
struct node { int k, t, m, a, b, f, n; };
struct nodes { node a[3000]; int n; };
constexpr void set(big &b, int i) { b.n = i; }
constexpr int get(const big &b) { return b.n; }
constexpr big make() { big b{}; return b; }
constexpr big take_out() { outer o{}; return o.b; }
constexpr nodes make_nodes() { nodes b{}; return b; }
"""


def loop(before: str, step: str, result: str = "s") -> str:
    """A function that does something in each round."""
    return (
        f"{BIG}constexpr int f(int n) {{ {before} int s = 0; "
        f"for (int i = 0; i < n; ++i) {{ {step} }} return {result}; }}"
    )


CASES = {
    "nothing": loop("", ""),
    "a big object": loop("big b{};", "", "b.n"),
    "its field is written": loop("big b{};", "b.n = i;", "b.n"),
    "its field is read": loop("big b{};", "s += b.n;"),
    "a member function writes": loop("big b{};", "b.set(i);", "b.n"),
    "a member function reads": loop("big b{};", "s += b.get();"),
    "a pointer to the field": loop("big b{}; int *p = &b.n;", "*p = i;", "b.n"),
    "a reference to it is passed": loop("big b{};", "set(b, i);", "b.n"),
    "a reference to const is passed": loop("big b{};", "s += get(b);"),
    "a field of a field is written": loop("outer o{};", "o.b.n = i;", "o.b.n"),
    "a member function of a field": loop("outer o{};", "o.b.set(i);", "o.b.n"),
    "a pointer to its array": loop(
        "big b{}; arrays p{b.a, 0};", "p.a[i] = i; ++p.n;", "b.n"
    ),
    "its array is written": loop("big b{};", "b.a[i] = i;", "b.n"),
    "an array alone": loop("int a[20000]{};", "a[i] = i;", "a[1]"),
    "the object is returned": loop("", "", "make().n"),
    "a field of another one is returned": loop("", "", "take_out().n"),
    "it is a constant": BIG
    + "constexpr big c = make(); constexpr int f(int) { return c.n; }",
    "3,000 nodes": loop("nodes b{};", "", "b.n"),
    "3,000 nodes are returned": loop("", "", "make_nodes().n"),
    "3,000 nodes are a constant": BIG
    + "constexpr nodes c = make_nodes(); constexpr int f(int) { return c.n; }",
}
READ = "static_assert(notre::detail::text_reader<p>::pattern.count.nodes > 0);"
FEWER_NODES = [("reader.hpp", "most_parts = (3 * Size) + 8;", "most_parts = Size + 8;")]
FEWER_GROUPS = [
    ("reader.hpp", "open_group open[Size + 8]", "open_group open[64]"),
    ("reader.hpp", "reference references[Size + 8]", "reference references[64]"),
    ("reader.hpp", "known_name names[Size + 8]", "known_name names[64]"),
]
WAYS = {
    "as it is": [],
    "a third of the nodes": FEWER_NODES,
    "64 open groups and names": FEWER_GROUPS,
    "both": FEWER_NODES + FEWER_GROUPS,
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


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    compiler = Compiler(parser.parse_args().command)
    bombs.MAX_SECONDS = 150
    print(f"{ROUNDS} rounds with an object of 20,000 numbers")
    end = f"\nstatic_assert(f({ROUNDS}) != -1);\n"
    compiler.show({name: code + end for name, code in CASES.items()}, rounds=ROUNDS)
    letters = declare("a" * 4000)
    codes = {
        "only the text": letters + "static_assert(p.size() > 0);",
        "4,000 letters": letters + READ,
        "a mix of 4,000 characters": declare("ab[c-e]x+(?:fg|h)" * 235) + READ,
        "1,000 words": HEAD + bombs.bombs()["1,000 words"],
    }
    with tempfile.TemporaryDirectory() as folder:
        for number, (name, changes) in enumerate(WAYS.items()):
            print(name)
            include = with_changes(changes, Path(folder, str(number)))
            compiler.show(codes, include, rounds=4000)


if __name__ == "__main__":
    main()
