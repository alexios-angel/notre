#!/usr/bin/env -S uv run --no-project
"""Compiles patterns that could take all of a computer, and says what each took.

Each is compiled alone. It has to end within 30 seconds of processor time and
with less than 1,000 MB of memory: because it compiles, or because notre refuses
it in words of its own. A compiler that takes twice the time, or 4 GB, is
stopped."""

import argparse
import ctypes
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from functools import partial
from pathlib import Path

INCLUDE = Path(__file__).resolve().parent.parent / "include"
MAX_SECONDS, MAX_MEMORY = 30, 1000
STOP = ["sh", "-c", 'ulimit -t 60; ulimit -v 4194304; exec "$@"', "sh"]
OWN_WORDS = re.compile(r"error.*notre: |error_by_notre")
ORDINARY = [
    r"[a-zA-Z0-9._%+\-]+@[a-zA-Z0-9.\-]+\.[a-zA-Z]{2,}",
    r"(https?)://([^/:\s]+)(?::([0-9]+))?(/[^?#\s]*)?(?:\?([^#\s]*))?(?:#(\S*))?",
    r"(?:(?:25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])\.){3}(?:25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])",
    r"(?<year>[0-9]{4})-(?<month>[0-9]{2})-(?<day>[0-9]{2})",
    r"([01][0-9]|2[0-3]):([0-5][0-9]):([0-5][0-9])(?:\.([0-9]+))?(Z|[+\-][0-9]{2}:[0-9]{2})",
    r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(?:-([0-9a-zA-Z.\-]+))?(?:\+([0-9a-zA-Z.\-]+))?",
    r"[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[1-5][0-9a-fA-F]{3}-[89abAB][0-9a-fA-F]{3}-[0-9a-fA-F]{12}",
    r"#(?:[0-9a-fA-F]{3}){1,2}",
    r"[+\-]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+\-]?[0-9]+)?",
    r"[a-zA-Z_][a-zA-Z0-9_]*",
    r"([a-z]+)|([0-9]+)|(\+|\-|\*|/|=|;|,|\(|\)|\{|\})",
    r"^\[(\w+)\]\s+(\S+)\s+-\s+(.*)$",
    r"\s*([\w.]+)\s*=\s*(?:\"([^\"]*)\"|([^\s#]+))\s*(?:#.*)?",
    r"\"(?:[^\"\\]|\\.)*\"",
    r"(GET|HEAD|POST|PUT|DELETE|PATCH|OPTIONS) (\S+) HTTP/([0-9])\.([0-9])",
    r"<([a-z][a-z0-9]*)(?:\s+[a-z\-]+=\"[^\"]*\")*\s*/?>",
    r"(?:/[^/\s]+)+/?",
    r"[$](?:[0-9]{1,3}(?:,[0-9]{3})*|[0-9]+)(?:\.[0-9]{2})?",
    r"M{0,3}(?:CM|CD|D?C{0,3})(?:XC|XL|L?X{0,3})(?:IX|IV|V?I{0,3})",
    r"(?:^|,)(?:\"((?:[^\"]|\"\")*)\"|([^,\"]*))",
]


class Memory(ctypes.Structure):
    """What Windows calls PROCESS_MEMORY_COUNTERS."""

    _fields_ = [
        ("size", ctypes.c_uint32),
        ("faults", ctypes.c_uint32),
        ("peak", ctypes.c_size_t),
        ("others", ctypes.c_size_t * 7),
    ]


def search(*patterns: str) -> str:
    """The code of a program that searches for each of these."""
    return "\n".join(
        f'bool f{i}(std::string_view s) {{ return bool(notre::search<R"~({p})~">(s)); }}'
        for i, p in enumerate(patterns)
    )


def bombs() -> dict:
    """What is compiled, by its name."""
    mix = "ab[c-e]x+(?:fg|h)"
    doubles = "(?<g0>x)" + "".join(
        f"(?<g{i}>(?&g{i - 1})(?&g{i - 1}))" for i in range(1, 25)
    )
    words = "|".join(
        "".join(chr(97 + i // 26**k % 26) for k in range(3)) + f"word{i}"
        for i in range(1000)
    )
    ordinary = [
        pattern.replace("a", letter) for letter in "abcde" for pattern in ORDINARY
    ]
    return {
        "a mix of 400 characters": search(mix * 23),
        "a mix of 4,000 characters": search(mix * 235),
        "1,000 words": search(words),
        "100 optional groups in a row": search("(?:a|bc)?" * 100),
        "repeats in repeats, 12 deep": search("(?:" * 12 + "a" + "+)+" * 12),
        "counts in counts": search("(?:" * 4 + "a|bc" + "){1,99}" * 4),
        "a count of a million": search("(?:ab?){1000000}", "[a-z]{0,1000000}x"),
        "calls that double 24 times": search(doubles),
        "200 captures": search("".join(f"([a-z]{{{1 + i % 3}}})" for i in range(200))),
        "300 groups in each other": search("(?:" * 300 + "a" + ")" * 300),
        "26 look-aheads": search(
            "".join(f"(?=.*{chr(97 + i)})" for i in range(26)) + ".{8,}"
        ),
        "an error after 4,000 characters": search(mix * 235 + "("),
        "backtracking without end while compiling": 'static_assert(!notre::match<"(a+)+b">("'
        + "a" * 60
        + '"));',
        "100 ordinary patterns": search(*ordinary),
    }


def wait_on_windows(process: subprocess.Popen) -> tuple:
    try:
        process.wait(2 * MAX_SECONDS)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()
    kernel, handle = ctypes.windll.kernel32, ctypes.c_void_p(int(process._handle))
    times = (ctypes.c_uint64 * 4)()  # begin, end, for the system, for itself
    kernel.GetProcessTimes(handle, *(ctypes.byref(times, 8 * i) for i in range(4)))
    memory = Memory(size=ctypes.sizeof(Memory))
    kernel.K32GetProcessMemoryInfo(handle, ctypes.byref(memory), memory.size)
    return (times[2] + times[3]) / 1e7, memory.peak / 1e6


def wait_for(process: subprocess.Popen) -> tuple:
    """Seconds of processor time and MB of memory that a compiler takes."""
    if os.name == "nt":
        return wait_on_windows(process)
    _, status, used = os.wait4(process.pid, 0)
    process.returncode = os.waitstatus_to_exitcode(status)
    unit = 1e6 if sys.platform == "darwin" else 1e3
    return used.ru_utime + used.ru_stime, used.ru_maxrss / unit


def compile_one(command: list, code: str) -> tuple:
    """Seconds, MB, and how it ended."""
    limited = [] if os.name == "nt" else STOP
    with tempfile.TemporaryDirectory() as folder, tempfile.TemporaryFile() as said:
        Path(folder, "bomb.cpp").write_text(
            f"#include <notre.hpp>\n#include <string_view>\n{code}\n"
        )
        process = subprocess.Popen(
            [*limited, *command, "-I", str(INCLUDE), "-c", "bomb.cpp"],
            cwd=folder,
            stdout=said,
            stderr=said,
        )
        seconds, memory = wait_for(process)
        said.seek(0)
        text = said.read().decode(errors="backslashreplace")
    if process.returncode == 0:
        return seconds, memory, "compiles"
    if OWN_WORDS.search(text):
        return seconds, memory, "is refused"
    return seconds, memory, f"FAILS with {process.returncode}: {text[:2000]}"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "command", nargs=argparse.REMAINDER, help="the compiler and its options"
    )
    command = parser.parse_args().command
    if not command:
        parser.error("which compiler?")
    names, codes = zip(*bombs().items())
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        ends = list(pool.map(partial(compile_one, command), codes))
    for name, (seconds, memory, end) in zip(names, ends):
        print(f"{name:42} {seconds:5.1f} s {memory:5.0f} MB  {end}")
    sys.exit(
        any(
            seconds > MAX_SECONDS or memory > MAX_MEMORY or end.startswith("FAILS")
            for seconds, memory, end in ends
        )
    )


if __name__ == "__main__":
    main()
