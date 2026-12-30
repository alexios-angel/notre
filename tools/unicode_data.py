#!/usr/bin/env -S uv run --no-project
"""Writes the tables in include/unicode-db/ from the files that Unicode publishes: unicode_data.hpp for \\p{...}, and
letter_cases.hpp for upper and lower case.

Take the version that the newest PCRE2 has, so that both give the same answers. Without a version it downloads
nothing, and only checks that nobody has changed a header by hand, or this program without running it again."""

import argparse
import hashlib
import io
import re
import sys
import urllib.request
import zipfile
from collections import Counter
from collections.abc import Iterator
from fractions import Fraction
from itertools import chain
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADERS = ROOT / "include/unicode-db"
CHARACTERS = 0x110000

LICENSE = """\
UNICODE LICENSE V3

COPYRIGHT AND PERMISSION NOTICE

Copyright (c) 1991-2026 Unicode, Inc.

NOTICE TO USER: Carefully read the following legal agreement. BY
DOWNLOADING, INSTALLING, COPYING OR OTHERWISE USING DATA FILES, AND/OR
SOFTWARE, YOU UNEQUIVOCALLY ACCEPT, AND AGREE TO BE BOUND BY, ALL OF THE
TERMS AND CONDITIONS OF THIS AGREEMENT. IF YOU DO NOT AGREE, DO NOT
DOWNLOAD, INSTALL, COPY, DISTRIBUTE OR USE THE DATA FILES OR SOFTWARE.

Permission is hereby granted, free of charge, to any person obtaining a
copy of data files and any associated documentation (the "Data Files") or
software and any associated documentation (the "Software") to deal in the
Data Files or Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, and/or sell
copies of the Data Files or Software, and to permit persons to whom the
Data Files or Software are furnished to do so, provided that either (a)
this copyright and permission notice appear with all copies of the Data
Files or Software, or (b) this copyright and permission notice appear in
associated Documentation.

THE DATA FILES AND SOFTWARE ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY
KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF
THIRD PARTY RIGHTS.

IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE
BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES,
OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THE DATA
FILES OR SOFTWARE.

Except as contained in this notice, the name of a copyright holder shall
not be used in advertising or otherwise to promote the sale, use or other
dealings in these Data Files or Software without prior written
authorization of the copyright holder.
"""

# The files with properties that a character has or doesn't have.
BINARY_FILES = [
    "PropList.txt",
    "DerivedCoreProperties.txt",
    "extracted/DerivedBinaryProperties.txt",
    "emoji/emoji-data.txt",
]
# Of no use outside of Unicode's own files, or no longer.
LEFT_OUT = re.compile("Other_.*|Expands_On_.*|Hyphen")
# CTRE had names for these before Unicode did, so their enumerators keep them.
OLD_NAMES = {
    "EBase": "Emoji_Modifier_Base",
    "EComp": "Emoji_Component",
    "EMod": "Emoji_Modifier",
    "EPres": "Emoji_Presentation",
    "ExtPict": "Extended_Pictographic",
}


class Unicode:
    """The data files of one version."""

    def __init__(self, archive: bytes) -> None:
        self.files = zipfile.ZipFile(io.BytesIO(archive))

    def lines(self, name: str) -> Iterator[list[str]]:
        """The fields of each line."""
        for line in self.files.read(name).decode().splitlines():
            if text := line.partition("#")[0].strip():
                yield [field.strip() for field in text.split(";")]

    def ranges(self, name: str) -> Iterator[tuple[range, list[str]]]:
        """The characters that a line is about, and what it says about them."""
        for where, *fields in self.lines(name):
            first, _, last = where.partition("..")
            yield range(int(first, 16), int(last or first, 16) + 1), fields

    def values(self, name: str, default: str) -> list[str]:
        """What a file says about each character."""
        values = [default] * CHARACTERS
        for where, fields in self.ranges(name):
            values[where.start : where.stop] = [fields[0]] * len(where)
        return values

    def names(self, of: str) -> list[list[str]]:
        """All names of each value of a property."""
        return [names for prop, *names in self.lines("PropertyValueAliases.txt") if prop == of]

    def binary(self) -> dict[str, set[int]]:
        """The characters that have each yes-or-no property."""
        having: dict[str, set[int]] = {}
        for where, fields in chain.from_iterable(map(self.ranges, BINARY_FILES)):
            if not LEFT_OUT.fullmatch(fields[0]):
                having.setdefault(fields[0], set()).update(where)
        return having


def word(name: str) -> str:
    """A name of Unicode as a name in C++."""
    return re.sub("[- ]", "_", name.lower())


def plain(name: str) -> str:
    """A name without all that doesn't matter when somebody writes it."""
    return re.sub("[-_ ]", "", name.lower())


def literal(data: bytes) -> str:
    """Bytes as strings, which compilers read much faster than lists of numbers."""
    lines, line, by_number = [], "", False
    for byte in data:
        # A digit behind a number would look like a part of it. MSVC warns even when the number is complete.
        by_number = not 32 <= byte < 127 or chr(byte) in '"\\?' or (by_number and chr(byte).isdigit())
        line += f"\\{byte:o}" if by_number else chr(byte)
        if len(line) > 90:
            lines, line, by_number = [*lines, line], "", False
    return "\n".join(f'    "{line}"' for line in [*lines, line])


def enumeration(name: str, entries: list[list[str]], last: str = "") -> str:
    """An enumeration. The first name of an entry is the enumerator, the others are the same."""
    seen, lines = set(), []
    for names in entries:
        first, *others = dict.fromkeys(map(word, names))
        others = [other for other in others if other not in seen]
        lines += [f"  {first},", *(f"  {other} = {first}," for other in others)]
        seen.update([first, *others])
    return "\n".join([f"enum class {name} {{", *lines, *([f"  {last}"] if last else []), "};", ""])


def number_table(name: str, numbers: list[int]) -> str:
    """The three levels of a uni::detail::number_table."""
    blocks: dict[bytes, int] = {}
    order = [blocks.setdefault(bytes(numbers[i : i + 16]), len(blocks)) for i in range(0, CHARACTERS, 16)]
    rows: dict[bytes, int] = {}
    pairs = b"".join(number.to_bytes(2, "little") for number in order)
    top = bytes(rows.setdefault(pairs[i : i + 64], len(rows)) for i in range(0, len(pairs), 64))
    if not any(numbers[-512:]):
        top = top.rstrip(top[-1:])
    text = ""
    for part, data in [("rows", top), ("blocks", b"".join(rows)), ("numbers", b"".join(blocks))]:
        text += f"inline constexpr unsigned char {name}_{part}[] =\n{literal(data)};\n"
    return text + f"inline constexpr number_table {name}{{{name}_rows, {len(top)}, {name}_blocks, {name}_numbers}};\n"


def name_list(name: str, numbers: dict[str, int]) -> str:
    """The text for uni::detail::find_name(). It has its length, because compilers are slow at finding the end."""
    text = "".join(f"{key} {numbers[key]};" for key in sorted(numbers))
    lines = re.findall(r".{1,90};", text)
    pieces = "\n".join(f'    "{line}"' for line in lines)
    return f"inline constexpr std::string_view {name}{{\n{pieces},\n    {len(text)}}};\n"


def bits(numbers: set[int], words: int) -> str:
    """A set of small numbers."""
    value = sum(1 << number for number in numbers)
    return "{{" + ", ".join(f"0x{value >> 64 * i & (1 << 64) - 1:x}" for i in range(words)) + "}}"


class Tables:
    """What the header says about each character."""

    def __init__(self, data: Unicode) -> None:
        self.data = data
        self.binary = data.binary()
        names_of = {name: names for names in data.lines("PropertyAliases.txt") for name in names}
        names_of["InCB"] = ["InCB"]  # which has values, but PCRE2 only asks whether there is one
        self.binary_names = [[OLD_NAMES.get(names[0], names[0]), *names] for names in map(names_of.get, self.binary)]
        self.order = sorted(range(len(self.binary)), key=lambda i: word(self.binary_names[i][0]))
        self.categories = [names[:2] for names in data.names("gc")]
        self.scripts = [["Zzzz", "Unknown"], *(names for names in data.names("sc") if names[0] != "Zzzz")]
        self.bidi = data.names("bc")

    def kinds(self) -> str:
        """Characters that have the same category, yes-or-no properties and place in clusters are of the same kind."""
        category = self.data.values("extracted/DerivedGeneralCategory.txt", "Cn")
        cluster = self.data.values("auxiliary/GraphemeBreakProperty.txt", "Other")
        flags = [0] * CHARACTERS
        for i, having in enumerate(self.binary.values()):
            for character in having:
                flags[character] |= 1 << i
        for character in self.binary["Extended_Pictographic"]:
            if cluster[character] == "Other":
                cluster[character] = "Picture"
        kinds = list(zip(category, cluster, flags, strict=True))
        numbers = self.number(kinds)
        return number_table("kinds", [numbers[kind] for kind in kinds]) + self.about_kinds(numbers)

    @staticmethod
    def number(kinds: list[tuple]) -> dict[tuple, int]:
        """Gives the most common kinds the numbers that are the shortest in a string. All that is new has number 0."""
        different = dict.fromkeys(tuple(kinds[i : i + 16]) for i in range(0, CHARACTERS, 16))
        blocks = Counter(kind for block in different for kind in block)
        blocks.pop(("Cn", "Other", 0))
        short = sorted(range(1, 256), key=lambda number: len(literal(bytes([number]))))
        assert len(blocks) < 256, "there are too many kinds of characters for one byte"
        return {("Cn", "Other", 0): 0} | {kind: short[i] for i, (kind, _) in enumerate(blocks.most_common())}

    def about_kinds(self, numbers: dict[tuple, int]) -> str:
        """The category and the place in clusters of each kind, and the kinds that have each property."""
        codes = [names[0] for names in self.categories]
        clusters = ["Other", *sorted({cluster for _, cluster, _ in numbers} - {"Other"})]
        category, cluster = bytearray(256), bytearray(256)
        for kind, number in numbers.items():
            category[number], cluster[number] = codes.index(kind[0]), clusters.index(kind[1])
        sets = [{n for kind, n in numbers.items() if kind[2] >> i & 1} for i in self.order]
        sets += [
            {n for kind, n in numbers.items() if self.is_in(kind[0], code)}
            for code in [*codes, "assigned", "Xan", "Xwd"]
        ]
        text = enumeration("cluster_part", [[cluster] for cluster in clusters])
        text += f"inline constexpr unsigned char category_of_kind[] =\n{literal(category)};\n"
        text += f"inline constexpr unsigned char cluster_part_of_kind[] =\n{literal(cluster)};\n"
        lines = [f"    {bits(having, 4)}, // {name}" for having, name in zip(sets, self.set_names(), strict=True)]
        return text + "\n".join(["inline constexpr number_set<4> kinds_with[] = {", *lines, "};", ""])

    @staticmethod
    def is_in(category: str, group: str) -> bool:
        """Whether a category belongs to a group of categories."""
        groups = {"LC": "Lu|Ll|Lt", "assigned": "(?!Cn)..", "Xan": "[LN].", "Xwd": "[LN].|Mn|Pc"}
        return re.fullmatch(groups.get(group, group + "." * (2 - len(group))), category) is not None

    def set_names(self) -> list[str]:
        """The enumerators of binary_prop that are sets of kinds."""
        return [word(self.binary_names[i][0]) for i in self.order] + [
            *(word(names[0]) for names in self.categories),
            *("assigned", "xan", "xwd"),
        ]

    def script_tables(self) -> str:
        """The script of each character, and the scripts in which some are used as well."""
        number = {name: i for i, names in enumerate(self.scripts) for name in names}
        script = [number[name] for name in self.data.values("Scripts.txt", "Unknown")]
        sets: dict[str, int] = {"": 0}
        used = [
            sets.setdefault(" ".join(sorted(v.split())), len(sets))
            for v in self.data.values("ScriptExtensions.txt", "")
        ]
        words = len(sets) // 64 + 1
        text = number_table("scripts", script) + number_table("extensions", used)
        text += f"inline constexpr number_set<{words}> extensions_with[] = {{\n"
        for names in self.scripts:
            having = {i for scripts, i in sets.items() if names[0] in scripts.split()}
            text += f"    {bits(having, words)}, // {word(names[0])}\n"
        return text + "};\n"

    def bidi_table(self) -> str:
        """The class of each character in the algorithm for texts that run from right to left."""
        number = {name: i for i, names in enumerate(self.bidi) for name in names}
        classes = [number["L"]] * CHARACTERS
        missing = re.findall(
            r"@missing: (\w+)\.\.(\w+); (\w+)", self.data.files.read("extracted/DerivedBidiClass.txt").decode()
        )
        for first, last, name in missing:
            classes[int(first, 16) : int(last, 16) + 1] = [number[name]] * (int(last, 16) + 1 - int(first, 16))
        for where, fields in self.data.ranges("extracted/DerivedBidiClass.txt"):
            classes[where.start : where.stop] = [number[fields[0]]] * len(where)
        return number_table("bidi_classes", classes)

    def ages(self) -> tuple[list[str], str]:
        """The versions of Unicode, and the one in which each character came."""
        since = self.data.values("DerivedAge.txt", "")
        versions = sorted(set(since), key=lambda version: [int(part) for part in version.split(".") if part])
        table = number_table("ages", [versions.index(version) for version in since])
        return versions[1:], table + name_list(
            "age_names", {version: i for i, version in enumerate(versions) if version}
        )

    def blocks(self) -> tuple[list[list[str]], str]:
        """The names of the blocks, and where they are."""
        aliases = {plain(name): names for names in self.data.names("blk") for name in names}
        found = list(self.data.ranges("Blocks.txt"))
        names = [["No_Block", "NB"], *([fields[0], *aliases[plain(fields[0])]] for _, fields in found)]
        text = "inline constexpr block_range block_ranges[] = {\n    {1, 0},\n"
        text += "".join(f"    {{0x{where[0]:04X}, 0x{where[-1]:04X}}}, // {fields[0]}\n" for where, fields in found)
        numbers = {plain(name): i for i, all_names in enumerate(names) if i > 0 for name in all_names}
        return names, text + "};\n" + name_list("block_names", numbers)

    def numbers(self) -> str:
        """The numbers that digits and other characters stand for."""
        texts = [""] * CHARACTERS
        for where, fields in self.data.ranges("extracted/DerivedNumericValues.txt"):
            texts[where.start : where.stop] = [fields[2]] * len(where)
        values = sorted(set(texts), key=lambda text: Fraction(text or -10))
        lines = [f"    {{{value.numerator}, {value.denominator}}}," for value in map(Fraction, values[1:])]
        table = number_table("numbers", [values.index(text) for text in texts])
        return table + "\n".join(["inline constexpr fraction fractions[] = {", "    {0, 0},", *lines, "};", ""])

    def all_names(self) -> str:
        """What may stand in \\p{...} alone. The numbers are those of binary_prop."""
        sets = [*(self.binary_names[i] for i in self.order), *self.categories, ["assigned"], ["Xan"], ["Xwd"]]
        others = [
            ["any"],
            ["ascii"],
            ["Xsp", "Xps"],
            ["Xuc"],
            *(["bidi" + names[0]] for names in self.bidi),
            *self.scripts,
        ]
        numbers = {plain(name): i for i, names in enumerate([*sets, *others]) for name in names}
        # This was a script for some characters that have two of them now.
        del numbers["hrkt"], numbers["katakanaorhiragana"]
        return name_list("property_names", numbers | {"l&": numbers["lc"]})


def header(data: Unicode, version: str) -> str:
    """The whole header."""
    tables = Tables(data)
    versions, ages = tables.ages()
    block_names, blocks = tables.blocks()
    of_binary = [tables.binary_names[i] for i in tables.order]
    single = [[name] for name in [*tables.set_names(), "any", "ascii", "xsp", "xuc"]]
    single += [["bidi_" + names[0]] for names in tables.bidi] + [[names[0]] for names in tables.scripts]
    ages_as_words = [["unassigned"], *(["v" + version.replace(".", "_")] for version in versions)]
    parts = [
        "#ifndef NOTRE_UNICODE_DATA_HPP\n#define NOTRE_UNICODE_DATA_HPP\n",
        '#include "unicode_tables.hpp"\n',
        f"// The tables of Unicode {version}.\n",
        "namespace uni {\n",
        enumeration("version : unsigned char", ages_as_words, f"latest_version = {ages_as_words[-1][0]}"),
        enumeration("category", tables.categories, "max"),
        enumeration("block", block_names, "max"),
        enumeration("script", tables.scripts, "max"),
        enumeration("property", of_binary, "max"),
        "namespace detail {\n",
        enumeration("binary_prop", single, "unknown"),
        tables.kinds(),
        tables.script_tables(),
        tables.bidi_table(),
        ages,
        blocks,
        tables.numbers(),
        tables.all_names(),
        "} // namespace detail\n} // namespace uni\n\n#endif",
    ]
    return "\n".join(parts) + "\n"


def same_letters(data: Unicode) -> Iterator[list[int]]:
    """The letters that are the same but for their case. Those of ASCII are left out."""
    same: dict[int, set[int]] = {}
    for where, (status, folded, *_) in data.ranges("CaseFolding.txt"):
        if status in "CS":
            same.setdefault(int(folded, 16), {int(folded, 16)}).update(where)
    for letters in same.values():
        yield sorted(letters - set(range(128)))


def letter_cases(data: Unicode, version: str) -> str:
    """The header with the way from each letter to the next one that is the same but for its case."""
    steps = [0] * CHARACTERS
    for ring in same_letters(data):
        for letter, following in zip(ring, ring[1:] + ring[:1], strict=True):
            steps[letter] = following - letter
    kinds = sorted(set(steps), key=lambda step: (abs(step), step))
    parts = [
        "#ifndef NOTRE_LETTER_CASES_HPP\n#define NOTRE_LETTER_CASES_HPP\n",
        '#include "unicode_tables.hpp"\n',
        f"// Upper and lower case beyond ASCII, as in Unicode {version}.\n",
        "namespace uni::detail {\n",
        "/// How far it is from a letter to the next one that is the same but for its\n/// case, and from the last of them back to the first.",
        "inline constexpr int case_steps[]{",
        *(f"    {', '.join(map(str, kinds[i : i + 10]))}," for i in range(0, len(kinds), 10)),
        "};\n",
        number_table("case_kinds", [kinds.index(step) for step in steps]),
        "} // namespace uni::detail\n\n#endif",
    ]
    return "\n".join(parts) + "\n"


def signed(text: str) -> str:
    """Puts in front of the header what --check wants to see."""
    program = hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
    content = hashlib.sha256(text.encode()).hexdigest()
    return f"/* Generated by tools/unicode_data.py. Don't change it by hand.\n   program {program}\n   content {content}\n\n{LICENSE}*/\n{text}"


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version", nargs="?", help="such as 17.0.0")
    parser.add_argument("--zip", type=Path, help="a copy of UCD.zip, instead of a download")
    args = parser.parse_args()
    makers = {"unicode_data.hpp": header, "letter_cases.hpp": letter_cases}
    if args.version:
        url = f"https://www.unicode.org/Public/{args.version}/ucd/UCD.zip"
        data = Unicode(args.zip.read_bytes() if args.zip else urllib.request.urlopen(url).read())
        for name, make in makers.items():
            (HEADERS / name).write_text(signed(make(data, args.version)), encoding="utf-8")
    for name in makers:
        text = (HEADERS / name).read_text(encoding="utf-8")
        if signed(text.partition("*/\n")[2]) != text:
            sys.exit(f"{name} is out of date: run tools/unicode_data.py with the version of Unicode")


if __name__ == "__main__":
    main()
