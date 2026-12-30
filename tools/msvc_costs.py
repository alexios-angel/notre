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

ROUNDS = 20_000
HEAD = "#include <notre.hpp>\n#include <string_view>\n"
WINDOWS = os.name == "nt"
LIMIT = ["/constexpr:steps100000000", "/Bt+"] if WINDOWS else []
CASES = {
    "nothing": "constexpr int f(int n) { return n; }",
    "an empty loop": "constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) { s += i & 1; } return s; }",
    "a small call": "constexpr int one(int i) { return i & 1; } constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) { s += one(i); } return s; }",
    "a call of a large function": "constexpr int one(int i) { if (i >= 0) { return i & 1; } "
    + "".join(f"if (i == -{k}) {{ i += {k}; }} " for k in range(1, 100))
    + "return i; } constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) { s += one(i); } return s; }",
    "a member that reads a field": "struct in { const int *text; int size; int at; constexpr int peek(int k = 0) const { return at + k < size ? text[at + k] : 0; } }; constexpr int t[10]{1}; constexpr int f(int n) { in a{t, 10, 0}; int s = 0; for (int i = 0; i < n; ++i) { s += a.peek(); } return s; }",
    "a write into 100 numbers": "struct out { int a[100]; int n; constexpr void add(int i) { a[n % 100] = i; ++n; } }; constexpr int f(int n) { out o{}; for (int i = 0; i < n; ++i) { o.add(i); } return o.n; }",
    "a write into 10,000 numbers": "struct out { int a[10000]; int n; constexpr void add(int i) { a[n % 10000] = i; ++n; } }; constexpr int f(int n) { out o{}; for (int i = 0; i < n; ++i) { o.add(i); } return o.n; }",
    "a write of a node": "struct node { int k, t, m, a, b, f, n; }; struct out { node a[1000]; int n; constexpr void add(const node &x) { a[n % 1000] = x; ++n; } }; constexpr int f(int n) { out o{}; for (int i = 0; i < n; ++i) { o.add({i, 1, 2, 3, 4, 5, 6}); } return o.n; }",
    "a write through a pointer": "struct store { int a[10000]; }; struct out { int *a; int n; constexpr void add(int i) { a[n % 10000] = i; ++n; } }; constexpr int f(int n) { store s{}; out o{s.a, 0}; for (int i = 0; i < n; ++i) { o.add(i); } return o.n; }",
    "a node that is returned": "struct node { int k, t, m, a, b, f, n; }; constexpr node make(int i) { return {i, 1, 2, 3, 4, 5, 6}; } constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) { s += make(i).a; } return s; }",
    "three calls in each other": "constexpr int a(int i) { return i & 1; } constexpr int b(int i) { return a(i); } constexpr int c(int i) { return b(i); } constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) { s += c(i); } return s; }",
    "a field of a field of a field": "struct x { int n; }; struct y { x a; int m; }; struct z { y b; int k; }; constexpr int f(int n) { z o{}; for (int i = 0; i < n; ++i) { o.b.a.n += i & 1; } return o.b.a.n; }",
    "a condition with three parts": "constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) { if (i >= 0 && (i < 5 || i > -5)) { ++s; } } return s; }",
    "a read of a constant with 10,000 numbers": "struct all { int a[10000]; }; constexpr all make() { all o{}; for (int i = 0; i < 10000; ++i) { o.a[i] = i & 1; } return o; } constexpr all t = make(); constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) { s += t.a[i % 10000]; } return s; }",
    "a switch with 20 cases": "constexpr int one(int i) { switch (i) { "
    + "".join(f"case {-k}: return {k + 5}; " for k in range(1, 21))
    + "default: return i & 1; } } constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) { s += one(i); } return s; }",
    "a loop inside": "constexpr int f(int n) { int s = 0; for (int i = 0; i < n; ++i) { for (int k = 0; k < 4; ++k) { s += k & 1; } } return s; }",
    "a string with a long character": '#include <string>\nconstexpr bool same() { std::string s; s += char(-28); return s == "\\xE4"; } static_assert(same()); constexpr int f(int n) { return n; }',
    "a view with a long character": '#include <string_view>\nconstexpr char c[2]{char(-28), 0}; static_assert(std::string_view(c) == "\\xE4"); constexpr int f(int n) { return n; }',
}
D = "notre::detail::"
RE = "notre::regex_builder<p>::type"
TABLE = f"{D}pattern_of<{RE}>::table"
STAGES = {
    "the text": "static_assert(p.size() > 0);",
    "as a template argument": "template <ctll::fixed_string> struct of { static constexpr int x = 1; }; static_assert(of<p>::x == 1);",
    "read": f"static_assert({D}text_reader<p>::pattern.count.nodes > 0);",
    "its type": f"using type = {RE}; type *use;",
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
WAYS = {
    "as it is": {},
    "parts are inline": {"PART": "inline", "WHOLE": ""},
    "parts are inline, the whole is flat": {"PART": "inline", "WHOLE": "NOTRE_FLATTEN"},
    "nothing is forced": {
        "PART": "inline",
        "WHOLE": "inline",
        "FORCE_INLINE": "inline",
    },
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


def with_macros(ways: dict, to: Path) -> Path:
    """A copy of the headers in which some macros mean something else."""
    shutil.copytree(bombs.INCLUDE, to)
    lines = "".join(
        f"#undef NOTRE_{name}\n#define NOTRE_{name} {text}\n"
        for name, text in ways.items()
    )
    path, before = to / "notre" / "utility.hpp", "#ifdef NOTRE_NO_SIMD"
    path.write_text(path.read_text().replace(before, lines + before, 1))
    return to


def measure_stages(compiler: Compiler, times: int) -> None:
    pattern = "ab[c-e]x+(?:fg|h)" * times
    print(f"a mix of {len(pattern)} characters")
    head = f'{HEAD}static constexpr ctll::fixed_string p = R"~({pattern})~";\n'
    compiler.show({name: head + code for name, code in STAGES.items()})


def measure_ways(compiler: Compiler, folder: Path) -> None:
    codes = {name: HEAD + bombs.bombs()[name] for name in SLOW}
    for number, (name, ways) in enumerate(WAYS.items()):
        print(name)
        include = with_macros(ways, folder / str(number))
        compiler.show(codes, include)
        print(
            compiler.run_benchmark(include, folder / f"speed{number}.exe"), flush=True
        )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    compiler = Compiler(parser.parse_args().command)
    bombs.MAX_SECONDS = 150
    print(f"{ROUNDS} rounds of something")
    end = f"\nstatic_assert(f({ROUNDS}) != -1);\n"
    compiler.show({name: code + end for name, code in CASES.items()}, rounds=ROUNDS)
    measure_stages(compiler, 118)
    measure_stages(compiler, 235)
    with tempfile.TemporaryDirectory() as folder:
        measure_ways(compiler, Path(folder))


if __name__ == "__main__":
    main()
