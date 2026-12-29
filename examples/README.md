# Examples

Small, self-contained programs demonstrating the library. Each file is
independently compilable against the headers in `../include` and prints
its results, and most also `static_assert` the same behaviour at compile
time.

| File | Shows |
|------|-------|
| [`match-basics.cpp`](match-basics.cpp) | `match` / `search` / `starts_with`, functors, constexpr matching, `(?#comments)`, octal and control escapes |
| [`extract-date.cpp`](extract-date.cpp) | capture groups via structured bindings, fully compile-time extraction |
| [`named-captures.cpp`](named-captures.cpp) | `(?<name>...)` / `(?P<name>...)` / `(?'name'...)` groups, `get<"name">()`, `to_number<R>()`, `to_optional_...()`, a group as a member of a class |
| [`lexer.cpp`](lexer.cpp) | classifying tokens with one alternation pattern |
| [`search-all.cpp`](search-all.cpp) | `search_all` ranges, pipe syntax, `iterator`/`sentinel`, multi-subject piping |
| [`split-tokenize.cpp`](split-tokenize.cpp) | `split` (with separator captures) and `tokenize` |
| [`flags-and-modes.cpp`](flags-and-modes.cpp) | `notre::case_insensitive`, inline `(?i)` modes, `notre::multiline` and `notre::singleline` |
| [`multiline.cpp`](multiline.cpp) | texts with lines: all of the `multiline_*` functions |
| [`diagnostics.cpp`](diagnostics.cpp) | what is wrong with a pattern: `valid`, `error_info`, `error_message`; how notre reads it: `dump_ast` |
| [`subroutines.cpp`](subroutines.cpp) | `(?1)` / `(?&name)` calls vs backreferences, brackets in brackets, `(?(DEFINE)...)` pattern libraries |
| [`conditionals.cpp`](conditionals.cpp) | `(?(1)yes\|no)` group and assertion conditions, the quoted-or-bare idiom |
| [`match-point-reset.cpp`](match-point-reset.cpp) | `\K` — required-but-unreported prefixes, variable-length lookbehind alternative |
| [`callouts.cpp`](callouts.cpp) | `(?C'name')` / `(?Cn)` with inline `ctll::callout` entries and a map handler, vetoing and observing |
| [`unicode.cpp`](unicode.cpp) | UTF-8 subjects, `\p{...}` properties, `\X` grapheme clusters |
| [`ctll-utilities.cpp`](ctll-utilities.cpp) | the standalone toolkit: `ctll::fixed_string`, `ctll::function`, `ctll::map` |
| [`cxx17-syntax.cpp`](cxx17-syntax.cpp) | the C++17 API: `ctll::fixed_string` patterns and the `_notre` UDL |

## Building

The build with CMake makes a test of each, so `ctest` runs them. To build one
alone:

```bash
clang++ -std=c++20 -I../include search-all.cpp -o search-all && ./search-all
```

`cxx17-syntax.cpp` shows the API for C++17. The others need C++20.
