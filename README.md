<h1 align="center">
  <img src=".github/banner.svg" width="100%" alt="notre: regular expressions for C++, set in stone">
</h1>

**Regular expressions that your compiler reads, checks and turns into machine code.**

[![CI](https://github.com/alexios-angel/notre/actions/workflows/ci.yml/badge.svg)](https://github.com/alexios-angel/notre/actions/workflows/ci.yml)
[![C++17 and later](https://img.shields.io/badge/C%2B%2B-17%20and%20later-blue)](#compilers)
[![Header only](https://img.shields.io/badge/header-only-blue)](#start-in-a-minute)
[![License](https://img.shields.io/badge/license-Apache--2.0%20with%20LLVM%20exception-blue)](LICENSE)

```c++
#include "notre.hpp"
#include <iostream>

int main() {
  const char *log = "12:04 GET /cats 200\n"
                    "12:05 GET /dogs 404\n"
                    "12:07 PUT /cats 500\n";

  for (auto [all, time, path, status] : notre::search_all<R"((\d\d:\d\d) \w+ (\S+) ([45]\d\d))">(log)) {
    std::cout << time << "  " << path << " failed with " << status << "\n";
  }
}
```

```text
12:05  /dogs failed with 404
12:07  /cats failed with 500
```

There is no regex engine in this program, and no pattern either. The compiler has read the pattern,
checked it, and written the code that you would have written by hand on a very patient day.

You don't have to believe that. Here is `notre::match<R"(\d\d)">(text)`, all of it, as clang
compiles it:

```asm
        cmp     rdi, 2                    ; shorter than two characters?
        jl      no
        movzx   eax, byte ptr [rsi]       ; the first one:
        add     al, -48
        cmp     al, 9                     ;   is it 0 to 9?
        ja      no
        movzx   eax, byte ptr [rsi + 1]   ; the second one:
        add     al, -48
        cmp     al, 10                    ;   is it 0 to 9 ...
        setb    cl
        cmp     rdi, 2                    ;   ... and the last one?
        sete    al
        and     al, cl
        ret
no:     xor     eax, eax
        ret
```

## Why you may like it

- **A typo in a pattern doesn't compile.** You see it, with the place and the reason, and your users
  never do:

  ```text
  error: static assertion failed: notre: regex syntax error at position 5 (line 1, column 6)
    a(b|c
         ^ a ) is missing
  ```

- **It is fast.** Finding every match in 16 MB of Mark Twain, with clang, on one core, on average over
  16 patterns ([all of them](#speed)):

  ```text
  notre        ##################################################  9.9 GB/s
  PCRE2 (JIT)  #######                                             1.3 GB/s
  RE2          ####                                                0.8 GB/s
  CTRE         ##                                                  0.3 GB/s
  std::regex                                                       0.03 GB/s
  ```

- **It is right.** It finds what [PCRE2](https://www.pcre.org) finds, the library behind the regexes of
  PHP and `grep -P`. More than 50,000 answers for 2,300 patterns say so ([how](#right-answers)).
- **It is kind to your build.** Twenty patterns take 1.7 seconds. A long pattern takes longer, but it
  never explodes ([figures](#what-it-costs-to-compile)).
- **It works while compiling, too.** `static_assert(notre::match<"[a-z]+">("yes"));` is fine.
- **It is one header.** No dependencies, nothing to set up when your program starts, and most matches
  never ask for memory.

notre grew out of [CTRE](https://github.com/hanickadot/compile-time-regular-expressions) by Hana
Dusíková, who had the idea and made it work. Programs for CTRE [run on notre unchanged](#moving-from-ctre).

**Contents:** [Start](#start-in-a-minute) | [Patterns](#patterns-in-a-minute) | [Examples](#learn-it-by-example) |
[Trouble](#when-something-is-wrong) | [Reference](#reference) | [Install](#install) |
[For experts](#for-experts) | [From CTRE](#moving-from-ctre) | [Contributing](#contributing)

## Start in a minute

1. Put [`notre.hpp`](single-header/notre.hpp) beside your code. That is the whole library.

   ```sh
   curl -O https://raw.githubusercontent.com/alexios-angel/notre/main/single-header/notre.hpp
   ```

2. Save this as `hello.cpp`:

```c++
#include "notre.hpp"
#include <iostream>

int main() {
  if (auto found = notre::search<"[0-9]+">("Agent 47 is late")) {
    std::cout << "Found " << found << "\n"; // Found 47
  }
}
```

3. Build and run it:

   ```sh
   c++ -std=c++20 hello.cpp -o hello && ./hello    # GCC, clang, Xcode
   cl /std:c++20 /EHsc hello.cpp && hello          # Visual Studio
   ```

You use CMake? See [Install](#install).

## Patterns in a minute

A pattern describes a text. Most characters stand for themselves, and a few have a job:

| You write | It matches |
|---|---|
| `cat` | the text "cat" |
| `.` | any character |
| `[abc]` `[a-z]` `[^0-9]` | one of these three, one from a to z, one that is no digit |
| `\d` `\w` `\s` | a digit, a letter or digit or `_`, a space or tab or line end |
| `a?` `a*` `a+` | one a or none, any number of them, at least one |
| `a{4}` `a{2,5}` | exactly four, two to five |
| `cat\|dog` | either of them |
| `(...)` | a group. It can be repeated as a whole, and you get its text |
| `^` `$` `\b` | the beginning, the end, the edge of a word |
| `\.` | a dot. The backslash takes the job away from `. * + ? ( ) [ ] { } \| ^ $ \` |

C++ has its own use for backslashes. Write patterns as raw strings, `R"(\d+)"`, and nobody gets confused.
What stands between `R"(` and `)"` is the pattern.

## Learn it by example

### Ask a question

```c++
std::cout << bool(notre::match<"[0-9]+">("2026")) << "\n";     // 1
std::cout << bool(notre::match<"[0-9]+">("in 2026")) << "\n";  // 0
std::cout << notre::search<"[0-9]+">("in 2026") << "\n";       // 2026
std::cout << notre::starts_with<"[a-z]+">("in 2026") << "\n";  // in
```

`match` wants the whole text to fit. `search` finds the first place that does. `starts_with` only looks
at the beginning. What you get is true if there was a match, and you can use it like its text.

### Take a text apart

Each pair of parentheses is a group, and out comes its text:

```c++
if (auto [all, year, month, day] = notre::match<R"((\d{4})-(\d\d)-(\d\d))">("1969-07-20"); all) {
  std::cout << day << "." << month << "." << year << "\n"; // 20.07.1969
}
```

Groups can have names, and texts can become numbers:

```c++
auto url = notre::match<R"((?<host>[^:/]+):(?<port>\d+)(?<path>/.*))">("example.org:8080/cats");

std::cout << url.get<"host">() << "\n";                 // example.org
std::cout << url.get<"port">().to_number() + 1 << "\n"; // 8081
std::cout << url.get<3>() << "\n";                      // /cats
```

### Maybe it's there, maybe it isn't

A group that took no part in the match is false:

```c++
auto url = notre::match<R"(([^:/]+)(?::(\d+))?)">("example.org");

int port = url.get<2>() ? url.get<2>().to_number() : 80;
std::cout << port << "\n"; // 80
```

`(?:...)` holds parts together like a group, but you don't get its text.

### Find them all

```c++
int sum = 0;
for (auto price : notre::search_all<R"(\$(\d+))">("tea $3, cake $5, boat $9000")) {
  sum += price.get<1>().to_number();
}
std::cout << sum << "\n"; // 9008
```

### Cut a text into pieces

`split` gives you what is between the matches:

```c++
for (auto word : notre::split<R"(\s*,\s*)">("ham,  eggs , spam")) {
  std::cout << "[" << word << "]";
}
```

```text
[ham][eggs][spam]
```

`tokenize` gives matches that follow each other without a gap, and stops where none begins. That makes
a lexer:

```c++
for (auto [token, number, name] : notre::tokenize<R"((\d+)|([a-z]+)|[-+*/=])">("x=40+2")) {
  std::cout << (number ? "number " : name ? "name " : "sign ") << token << "\n";
}
```

```text
name x
sign =
number 40
sign +
number 2
```

### Upper case, lower case, line by line

```c++
std::cout << notre::search<"hello", notre::case_insensitive>("Say HELLO") << "\n"; // HELLO
std::cout << notre::multiline_search<"^b.*$">("apple\nbanana\ncherry") << "\n";    // banana
```

`(?i)hello` and `(?m)^b.*$` say the same inside of the pattern.

### Let the compiler do it

Everything here works while compiling, so the compiler can check your constants for you:

```c++
constexpr std::string_view version = "3.11.0";
static_assert(notre::match<R"(\d+\.\d+\.\d+)">(version), "a version has three numbers");
```

It can also do things that nobody asked for. A row of ones is no prime number if it is a smaller row,
repeated:

```c++
static_assert(!notre::match<R"(1?|(11+?)\1+)">("11111111111"));  // 11 is a prime number
static_assert(notre::match<R"(1?|(11+?)\1+)">("111111111111"));  // 12 isn't
```

### Brackets in brackets in brackets

They say that a regex can't do this. `(?R)` stands for the whole pattern once more, inside of itself:

```c++
auto found = notre::search<R"(\((?:[^()]|(?R))*\))">("f(a, g(b, (c)), d) + h(x)");
std::cout << found << "\n"; // (a, g(b, (c)), d)
```

Take that further, give the parts names, and you have a checker for JSON. `(?(DEFINE)...)` holds parts that only
match when `(?&name)` calls them:

```c++
constexpr auto is_json = notre::match<
    R"((?(DEFINE)(?<value>\s*(?:(?&object)|(?&array)|(?&string)|(?&number)|true|false|null)\s*))"
    R"((?<string>"(?:[^"\\]|\\.)*"))"
    R"((?<number>-?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?))"
    R"((?<array>\[(?:(?&value)(?:,(?&value))*|\s*)\]))"
    R"((?<object>\{(?:(?&pair)(?:,(?&pair))*|\s*)\}))"
    R"((?<pair>\s*(?&string)\s*:(?&value)))(?&value))">;

static_assert(is_json(R"({"cats": [1, 2.5, {"name": "Tom"}], "dogs": null})"));
static_assert(!is_json(R"({"cats": [1, 2, ]})"));
```

Your compiler has just read JSON. It took half a second.

### One thing to remember

A result points into your text and doesn't copy it. So the text has to live as long as the result does.
When you want to keep a match for longer, make a copy with `to_string()`:

```c++
std::string word;
{
  std::string line = "the last word";
  word = notre::search<R"(\w+$)">(line).to_string();
} // line is gone, word isn't
std::cout << word << "\n"; // word
```

More to read and run is in [`examples/`](examples).

## When something is wrong

**The pattern doesn't compile.** GCC 14, clang 20 and newer ones show the place and the reason, as at the
top of this page. Older ones, and Visual Studio, only give the place, as in `problem_at_position<5>`.
With every compiler you can ask, and the answer is no error:

```c++
static_assert(!notre::valid<"a(b|c">);
std::cout << notre::error_message<"a(b|c">() << "\n";
```

```text
notre: regex syntax error at position 5 (line 1, column 6)
  a(b|c
       ^ a ) is missing
```

**It compiles, but finds nothing.**

- `match` wants the whole text to fit. Did you mean `search`?
- `"\d"` in an ordinary string isn't what you mean. Write `R"(\d)"`.
- `$` is the very end of the text, and `.` also matches a line end. For texts with lines take the
  `multiline_` functions.
- Letters such as é need [Unicode](#unicode).

**It finds something else than you think.** Let notre tell you how it has read the pattern:

```c++
std::cout << notre::debug::dump_ast<R"((?<word>\w+)(?:\s+|,)*?\1$)">();
```

```text
sequence
  capture #1 <word>
    + (one or more) greedy
      \w (a word character)
  * (zero or more) lazy
    alternation
      + (one or more) greedy
        \s (a space)
      character ','
  back-reference \1
  anchor $ (line end)
```

**It finds something wrong.** Then notre has a bug, and nothing is more important than that. Please
[tell us](https://github.com/alexios-angel/notre/issues) the pattern and the text.

## Reference

<details>
<summary><b>Functions</b></summary>

All of them take a pattern, then options if you want, and then a text: `notre::search<pattern, option>(text)`.

| Function | What it gives |
|---|---|
| `match` | a result, if the whole text fits |
| `search` | the first match |
| `starts_with` | a match at the beginning |
| `search_all` | a range of all matches |
| `split` | a range of the pieces between the matches |
| `tokenize` | a range of matches that follow each other without a gap |
| `iterator` | an iterator over all matches. Its end is `notre::sentinel` |
| `valid<pattern>` | whether the pattern is right, as a `bool` |
| `error_message<pattern>()` | what is wrong with it, as a text |
| `error_info<pattern>()` | the same in parts: `kind`, `position`, `line`, `column`, `reason` |
| `debug::dump_ast<pattern>()` | how notre has read it |

- `match`, `search`, `starts_with`, `search_all`, `split`, `tokenize` and `iterator` have a twin for texts
  with lines, such as `multiline_search`.
- They are objects, so you can give them names and pass them around:
  `constexpr auto is_word = notre::match<"[a-z]+">;`
- A **text** can be a `const char *`, a `std::string`, a `std::string_view`, a `std::vector<char>`, a
  `std::deque<char>`, anything else with `begin()` and `end()`, or a pair of iterators. `char`, `wchar_t`,
  `char8_t`, `char16_t` and `char32_t` will do.
- They also work behind a pipe: `text | notre::search_all<"[0-9]+">`. With a range of texts,
  `lines | notre::match<"[a-z]+">` gives one result for each text that matches.

</details>

<details>
<summary><b>Results</b></summary>

A result and each group in it have the same members:

| Member | What it gives |
|---|---|
| `if (result)` | whether there is a match, or the group took part in it |
| `to_view()` | the text, as a `std::string_view` into yours |
| `to_string()` | a copy of the text. This one needs `#include <string>` |
| `to_number<int>()` | the number that it says, or 0. `to_number<int>(16)` reads hexadecimal digits |
| `to_optional_view()`, `to_optional_string()`, `to_optional_number<int>()` | the same as a `std::optional`, which is empty if the group took no part |
| `size()`, `data()`, `begin()`, `end()` | what you expect |
| `result == "text"`, `out << result` | these work, too |

All of them work while compiling, too. `to_string()` needs C++20 for that, and `to_number<double>()` reads up to 15
digits there:

```c++
constexpr auto address = notre::match<R"((.+):(\d+))">("localhost:8080");
static_assert(address.get<2>().to_number() == 8080);
```

A result also has `get<1>()` and `get<"name">()` for its groups, and `count()`, the number of groups and one
for the whole match, which is `get<0>()`. Structured bindings give all of them in this order.

```c++
auto time = notre::match<R"((\d+):(\d+)(?::(\d+))?)">("12:30");
std::cout << time.count() << " " << time.size() << " " << time.get<2>().to_number<short>() << "\n"; // 4 5 30
std::cout << time.get<3>().to_optional_number().value_or(-1) << "\n";                                // -1
```

</details>

<details>
<summary><b>Options</b></summary>

| Behind the pattern | In the pattern | What it does |
|---|---|---|
| `notre::case_insensitive` (`notre::ci`) | `(?i)` | a is A |
| `notre::case_sensitive` (`notre::cs`) | `(?-i)` | a isn't A, which is the default |
| `notre::multiline`, or a `multiline_` function | `(?m-s)` | `^` and `$` match at each line, `.` stops at its end |
| `notre::singleline` | `(?s-m)` | the opposite, which is the default |
| `notre::with_callouts<...>` | | see [Callouts](#callouts) |
| | `(?n)` | `(...)` is like `(?:...)`. Only groups with a name count |
| | `(?U)` | `a+` takes few, and `a+?` many |
| | `(?^)` | puts off `i`, `m`, `s` and `n` |

An option in the pattern counts from there to the end of its group. `(?im-s)` puts two on and one off.

</details>

<details>
<summary><b>Syntax</b></summary>

notre reads the syntax of Perl and PCRE2. What it can't read is an error, never a guess.

| Characters | |
|---|---|
| `\n` `\r` `\t` `\f` `\e` `\a` `\0` | line feed, carriage return, tab, form feed, escape, bell, zero |
| `\x41` `\x{1F600}` `\u0041` `\o{101}` `\101` `\N{U+41}` `\cA` | by number, and Ctrl-A |
| `\d` `\w` `\s` `\h` `\v` and `\D` `\W` `\S` `\H` `\V` | digits, words, space, space in a line, line ends, and their opposites |
| `.` `\N` `\X` | any character, any but a line end, a character with its accents |
| `[a-z_]` `[^a-z]` `[[:alpha:]]` `[\d\-]` | sets |
| `\p{L}` `\p{Greek}` `\P{Lu}` | by property, see [Unicode](#unicode) |

| Repeating | |
|---|---|
| `*` `+` `?` `{3}` `{3,}` `{3,5}` `{,5}` | as often as possible |
| `*?` `+?` `??` `{3,5}?` | as seldom as possible |
| `*+` `++` `?+` `{3,5}+` | as often as possible, and never fewer afterwards |

| Places | |
|---|---|
| `^` `$` | the beginning and the end, or those of a line |
| `\A` `\z` `\Z` | the beginning, the end, the end or a line end before it |
| `\b` `\B` | the edge of a word, anywhere else |
| `\G` | where the search begins, which is behind the match before |
| `\K` | the match begins here, whatever came before |

| Groups | |
|---|---|
| `(...)` `(?:...)` `(?>...)` | a group, one without a number, one that never changes its mind |
| `(?<name>...)` `(?'name'...)` `(?P<name>...)` | with a name |
| `(?\|(a)\|(b))` | the groups of each branch have the same numbers |
| `\1` `\g{1}` `\g{-1}` `\k<name>` `(?P=name)` | the same text again |
| `(?1)` `(?-1)` `(?&name)` `(?P>name)` `\g<name>` | the same pattern again |
| `(?R)` `(?0)` | the whole pattern again |
| `(?(1)yes\|no)` `(?(<name>)yes\|no)` `(?(?=...)yes\|no)` | depends on a group, or on a look |
| `(?(R)yes\|no)` `(?(R1)yes\|no)` `(?(R&name)yes\|no)` | depends on whether something calls this part |
| `(?(DEFINE)...)` | groups that are only there to be called |

| Looks | |
|---|---|
| `(?=...)` `(?!...)` | what comes next, or doesn't |
| `(?<=...)` `(?<!...)` | what came before, or didn't. It can have any length |

| Other things | |
|---|---|
| `(?i)` `(?m)` `(?s)` `(?n)` `(?U)` `(?-i)` `(?im-s)` `(?^)` | options |
| `(?#...)` | a comment |
| `(?C1)` `(?C'name')` | a callout |

</details>

<details>
<summary><b>Unicode</b></summary>

### Unicode

Take `notre-unicode.hpp` and `unicode-db.hpp` instead of `notre.hpp`. Then `\p{...}` works, and a
`char8_t` text is read as UTF-8, character by character:

```c++
std::cout << bool(notre::match<".{6}">("Zürich")) << "\n";   // 0
std::cout << bool(notre::match<".{6}">(u8"Zürich")) << "\n"; // 1

std::u8string_view city = notre::search<R"(\p{Greek}+)">(u8"I'd love to see Αθήνα!");
std::cout.write(reinterpret_cast<const char *>(city.data()), city.size()) << "\n"; // Αθήνα
```

Zürich has six characters in seven bytes, and only `u8` says that they belong together.

- A pattern with letters beyond ASCII has to be `u8"é"`, `u"é"`, `U"é"` or `L"é"`. In `"é"` each byte counts as a
  character, unless you define `NOTRE_STRING_IS_UTF8` in all files of your program.
- The properties are those of Unicode 17, as in PCRE2 10.50: general categories (`L`, `Lu`), scripts (`Greek`), classes
  for bidirectional text (`bidi_class=AL`), and yes-or-no properties (`Emoji`, `Alphabetic`). Capitals, spaces, `_` and
  `-` make no difference in a name.
- `\w`, `\d`, `\s`, `\b` and case-insensitive matching know only ASCII, as in PCRE2 without its `UCP` option.
- Wrong UTF-8 in a text reads as U+FFFD. Nothing is read twice or skipped.

</details>

<details>
<summary><b>Callouts</b></summary>

### Callouts

`(?C'name')` calls a function of yours in the middle of a match. It can watch, or it can say no, and then
notre looks for another way:

```c++
constexpr auto at_most_two = [](const auto &here) { return here.position - here.match_start <= 2; };
using limit = notre::with_callouts<ctll::callout<"limit", at_most_two>>;

std::cout << notre::search<"[0-9]+(?C'limit')", limit>("year 2026"sv) << "\n"; // 20
```

- The function gets a `notre::callout_data`: `number`, `name`, `subject`, `position`, `match_start`. It gives a
  `bool`, a `notre::callout_result`, or nothing at all.
- `(?C7)` belongs to `ctll::callout<7, function>`.
- For names that are only known at run time, give `with_callouts` a type with a static function `callouts()`
  that returns a `ctll::map`, as in [`examples/callouts.cpp`](examples/callouts.cpp).
- They need C++20 and a text that lies in one piece, and can't be in a look-behind. Without a function they do
  nothing.

</details>

<details>
<summary><b>C++17</b></summary>

### C++17

Before C++20 a pattern can't stand between `<` and `>`, so it needs a variable. The same goes for the names
of groups:

```c++
// C++17
#include "notre.hpp"
#include <iostream>

inline constexpr auto date = ctll::fixed_string{R"((?<year>\d{4})-(\d\d))"};
inline constexpr auto year = ctll::fixed_string{"year"};

int main() {
  std::cout << notre::match<date>("1969-07").get<year>() << "\n"; // 1969
}
```

GCC and clang also know `"[a-z]+"_notre.match(text)`, with `using namespace notre::literals`. GCC wants
`NOTRE_ENABLE_LITERALS` defined for that, and no `-pedantic`.

</details>

## Install

| You have | You do |
|---|---|
| nothing | copy [`single-header/notre.hpp`](single-header/notre.hpp) |
| CMake | see below |
| `pkg-config` | after `cmake --install`: `c++ -std=c++20 $(pkg-config --cflags notre) main.cpp` |
| C++23 modules | see below, too. Tested with CMake 4.5, GCC 16 and clang 23, which all can `import std` |

```cmake
include(FetchContent)
FetchContent_Declare(notre GIT_REPOSITORY https://github.com/alexios-angel/notre GIT_TAG main)
FetchContent_MakeAvailable(notre)
target_link_libraries(your-program PRIVATE notre::notre)
```

`add_subdirectory(notre)` does the same with a copy of your own. After `cmake --install`,
`find_package(notre REQUIRED)` finds it. `NOTRE_CXX_STANDARD` is the oldest C++ that you want to allow, 20 if
you say nothing.

<details>
<summary>With <code>import notre;</code></summary>

```cmake
cmake_minimum_required(VERSION 3.30)
set(NOTRE_MODULE ON)
include(notre/cmake/import-std.cmake) # before project()
project(your-program LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
add_subdirectory(notre)
```

</details>

### Compilers

| | C++17 | C++20 and later |
|---|---|---|
| GCC | 9 and later | 10 and later |
| clang, with libstdc++ or libc++ | 14 and later | 14 and later |
| Xcode | 16 and later | 16 and later |
| Visual Studio | | 2019 16.11 and later (MSVC 14.29) |

[CI](.github/workflows/ci.yml) builds and runs all tests with them.

## For experts

### Speed

Measured on an AMD EPYC 9R14 (AWS c7a.xlarge), one core, with `-O3 -std=c++20`, against PCRE2 10.50 with its JIT,
RE2 of December 2026 and CTRE 3.11.0. A search finds every match in 16 MB of Mark Twain's works. All
libraries were asked for the same matches.

| Search, GB/s | CTRE | notre | PCRE2 | RE2 |
|---|---:|---:|---:|---:|
| clang 23, geometric mean of 16 patterns | 0.31 | **9.92** | 1.31 | 0.83 |
| GCC 16 | 0.54 | **10.10** | 1.31 | 0.83 |

<details>
<summary>All 16 patterns</summary>

| Pattern, clang 23, GB/s | CTRE | notre | PCRE2 | RE2 |
|---|---:|---:|---:|---:|
| `Twain` | 1.75 | 20.11 | **25.81** | 14.78 |
| `(?i)Twain` | 1.04 | 15.05 | **21.35** | 3.17 |
| `[a-z]shing` | 0.41 | **17.52** | 0.28 | 0.70 |
| `Huck[a-zA-Z]+\|Saw[a-zA-Z]+` | 0.95 | **18.51** | 16.50 | 0.68 |
| `\b\w+nn\b` | 0.12 | **16.02** | 0.30 | 0.70 |
| `[a-q][^u-z]{13}x` | 0.19 | **17.34** | 0.19 | 0.22 |
| `Tom\|Sawyer\|Huckleberry\|Finn` | 0.51 | **10.15** | 7.76 | 0.69 |
| `(?i)Tom\|Sawyer\|Huckleberry\|Finn` | 0.55 | **3.96** | 0.43 | 0.68 |
| `.{0,2}(Tom\|Sawyer\|Huckleberry\|Finn)` | 0.03 | **9.98** | 0.12 | 0.69 |
| `.{2,4}(Tom\|Sawyer\|Huckleberry\|Finn)` | 0.03 | **10.12** | 0.13 | 0.69 |
| `Tom.{10,25}river\|river.{10,25}Tom` | 0.74 | **14.22** | 7.06 | 0.70 |
| `[a-zA-Z]+ing` | 0.05 | **5.10** | 0.35 | 0.51 |
| `\s[a-zA-Z]{0,12}ing\s` | 0.11 | **2.99** | 0.25 | 0.55 |
| `([A-Za-z]awyer\|[A-Za-z]inn)\s` | 0.32 | **2.65** | 0.28 | 0.70 |
| `["'][^"']{0,30}[?!\.]["']` | 0.58 | **7.63** | 3.07 | 0.67 |
| `[0-9]+` | 1.79 | 18.28 | **19.15** | 0.67 |

</details>

With short texts, getting started is most of the work. These are nanoseconds for one `match()` of a text such
as a date, an address or a number, on average over 20 patterns:

| | CTRE | notre | PCRE2 | RE2 | `std::regex` |
|---|---:|---:|---:|---:|---:|
| clang 23 | 32.5 | **5.5** | 40.1 | 58.7 | 292 |
| GCC 16 | 10.0 | **5.4** | 40.0 | 58.9 | 622 |

**Where notre is slow.** A loop around something that can match in several ways, such as
`(?:[A-Z][a-z]+ ?)+`, or a group that calls itself, doesn't become code yet. An interpreter does the work, at 3 to
80 MB/s where it has to look at every place, and PCRE2's JIT gets 2 to 4 GB/s there. In return such a loop can't bring
your program down: `(a+)+b` on a million a's takes a tenth of a second, and on two million twice as long. An engine that
just tries all ways would still be busy when the sun goes out.

### What it costs to compile

Seconds and megabytes for one file, with `-O2` on the same machine:

| | clang, CTRE | clang, notre | GCC 16, CTRE | GCC 16, notre |
|---|---:|---:|---:|---:|
| only the header | 0.4 s, 110 MB | 0.4 s, 106 MB | 0.4 s, 91 MB | 0.4 s, 89 MB |
| a pattern for e-mail addresses | 0.7 s, 147 MB | 0.5 s, 125 MB | 0.7 s, 140 MB | 0.5 s, 113 MB |
| 20 patterns | 10.2 s, 585 MB | **1.7 s, 156 MB** | 7.6 s, 509 MB | **2.0 s, 209 MB** |
| `word\|word\|...`, 150 words | 41 s, 3,560 MB | **0.7 s, 127 MB** | 47 s, 2,335 MB | **1.0 s, 130 MB** |
| one pattern of 500 characters | gave up after 4 GB | **0.9 s, 137 MB** | gave up after 4 GB | **0.9 s, 153 MB** |

The work grows with the length of a pattern, never with a power of it.

### Right answers

A regex library that is fast and wrong is only wrong. So notre is compared with PCRE2 10.50, for each pattern in every
way that a program can ask: whole text, beginning, anywhere, all matches, all groups, while compiling and at run
time.

| | 1,500 random patterns | 1,237 patterns of PCRE2's own tests |
|---|---|---|
| CTRE 3.11.0 | reads 1,480, 1,823 wrong answers | reads 648, 401 wrong answers |
| notre | reads 1,500, no wrong answer in 45,879 | reads 877, no wrong answer in 6,300 |

What notre doesn't read is an error while compiling, because the pattern uses
[syntax that notre doesn't have](#what-differs-from-pcre2). Fuzzers with sanitizers go on where these tests end.

### Limits

- The compiler has to know the pattern. If your users type it in, take PCRE2 or RE2.
- Each pattern becomes code, one or two kB of it on average.
- While compiling, a match may take 50,000 steps, or 15,000 with clang and MSVC, whose own limits are lower. That
  is enough for texts of some hundred to some thousand characters. Define `NOTRE_MAX_CONSTEXPR_STEPS` if you need
  more, and tell your compiler, too (`-fconstexpr-steps`, `-fconstexpr-ops-limit`, `/constexpr:steps`).
- Most patterns need no memory from the heap. Loops whose rounds have to be remembered do, once a match gets long.
  If there is none left, the program ends.
- Some matches take longer than linear time, as in every library that has back-references: with back-references,
  conditions, calls or callouts in a loop, with rows such as `a*a*a*b`, and with texts that have no index, such as
  a `std::list`.
- A result points into your text. Keep the text, and don't change it, for as long as you use the result.
- `\b`, look-behinds and, in texts with lines, `^` look at the character before a place. A text that can only be
  read forwards, such as a `std::forward_list`, can't show them that, and the compiler says so.
- Define notre's macros alike in all files of a program, and compile all files with the same `-m` flags.

### What differs from PCRE2

notre starts with the two options `DOTALL` and `DOLLAR_ENDONLY`, so `.` matches a line end and `$` only the very end.
In multiline mode both are off, and `MULTILINE` is on. A line ends with `\n`, and with nothing else.

**What notre doesn't read:** `(?i:...)`, `(?x)`, two groups with one name after `(?J)`, verbs such as `(*SKIP)`,
`\Q...\E`, `\R`, `\C`, `[[:<:]]`, callouts with other quotes than `'` and `"`, and letters beyond ASCII in the names of
groups. Each of them is an error that says so.

**What it does otherwise:**

- `\X` is a character and the marks behind it, not all that Unicode calls a grapheme cluster.
- Letters beyond ASCII have no upper and lower case.
- A group that calls itself at the place where it began doesn't match. PCRE2 sometimes goes on, and sometimes gives an error.
- Wrong UTF-8 is read as U+FFFD. PCRE2 gives an error.
- A look-behind can't have callouts.
- `\p{Bidi_Mirrored}` has the 554 characters that Unicode gives it. PCRE2 10.50 has 126 fewer.

**What it has and PCRE2 doesn't:** look-behinds of any length, such as `(?<=a+)`, long names of properties, such as
`\p{Letter}`, `\p{Block=Greek}` and `\p{Age=10.0}`, `\u0041`, `\u{41}`, and `(?c)`.

### What differs from CTRE

**Right answers.** notre matches in all of these, CTRE 3.11.0 in none:

| Pattern | Text | |
|---|---|---|
| `(?:a+\|ab)+c` | `aabc` | a loop has to try the other way |
| `^(a?)+b` | `b` | a round of a loop may be empty |
| `(?i)a\|b` | `B` | an option holds behind the `\|`, too |
| `(?i)(ab)\d\1` | `Ab4ab` | and for back-references |
| `b\Z` | `ab\n` | `\Z` matches before the last line end |
| `(?ms)^B` | `a\nB` | two options at once |
| `[^]b]` | `a]b` | a bracket that comes first is a character |

And `a?` gives CTRE's `search_all` the same empty match for ever, where it doesn't begin with a match.

**Fewer surprises.** `[z-a]`, `[^]`, `a{2,1}`, `a{1,0}`, `^*`, `[:digit:]` outside of a set, and two groups with one name
are errors. CTRE takes them all, and then they match nothing, or something odd.

**More syntax:** calls `(?1)` and `(?R)`, conditions `(?(1)a|b)`, `(?(DEFINE)...)`, `(?|...)`, `\K`, `\G`, comments,
callouts, `(?P<name>...)`, `(?'name'...)`, `\k<name>`, `\o{101}`, `\cA`, `{,3}`, `\X`, and characters that need no
backslash because there is no doubt, as in `[a-]` or `a{`.

**More help:** messages with the place of a mistake, `valid`, `error_message`, `error_info` and `dump_ast`.

**A lighter header.** `notre.hpp` doesn't bring `<string>` and `<tuple>` with it, which take compilers a quarter of the
time for the whole library. Include them yourself where you use them, `to_string()` too. `compat/ctre.hpp` still has them.

### How it works

```mermaid
flowchart LR
  pattern["a(b|c)+"] --> reader --> table["table<br>of nodes"]
  table --> machine["machine<br>(interpreter)"] --> constant["matches<br>while compiling"]
  table --> plan --> finder["finder<br>(SIMD)"] --> code["your<br>program"]
  plan --> matcher["matcher<br>(code)"] --> code
  table --> types["types<br>of CTRE"]
```

1. The **reader** (`reader.hpp`, `set_reader.hpp`, `cursor.hpp`) is an ordinary `constexpr` function. It goes through the text
   once and writes nodes into arrays. CTRE makes types and instantiates templates for each character, and that is
   where its compile time goes.
2. While compiling, the **machine** (`machine.hpp`) walks over this table and matches. It keeps its own stack, so the
   compiler's limit for recursion doesn't matter, and it remembers where a loop has failed, so a hostile pattern
   can't keep it busy for ever.
3. For run time, the **plan** (`plan.hpp`, `part_plan.hpp`) says for each node how long its matches are, with which
   characters they begin and end, whether it can match in one way or in several, and whether its neighbours could want
   the same characters. Where they can't, a loop never has to give anything back.
4. The **matcher** (`compiled.hpp`) makes code of it: a few functions that are templates over the number of a node,
   which the compiler inlines into each other.
5. The **finder** (`needles.hpp`, `finder.hpp`) knows which characters every match has to have, and which of them are
   rare in texts. For `[a-z]shing` it looks for a g four places behind an s, at 16 places at once or at 32 with
   `-mavx2`, and the matcher only sees what is left.
6. CTRE's **types** (`ast.hpp`) are made only when somebody asks for them.

Where a wrong answer would be possible, notre takes the slower way. That is why some loops go to the machine at run
time, too.

### How to extend it

Most new syntax is a new way to write something that the table can already hold. Then the reader is the only place
to change. This is all of `\X`, which stands for `(?>\P{M}\p{M}*)`:

```cpp
// reader.hpp, in read_escape()
case U'X':
  return add_grapheme();

constexpr void add_grapheme() {
  const int name = out.add_unit(U'M');
  out.add_unit(U'\0');
  out.begin(part::atomic);
  const set_item mark{item_kind::property, true, static_cast<char32_t>(name), 0};
  out.add_bare_set(mark);
  out.add_bare_set({mark.kind, false, mark.low, mark.high});
  out.repeat(0, none, 0);
  out.end();
}
```

Something really new needs a node of its own: a `part` in `table.hpp`, a case in `machine.hpp` that matches it, and one
in `plan.hpp` where `choose()` says `way::unknown`. That sends the pattern to the machine at run time, too. So a new part
is right first, and gets fast later, when `compiled.hpp` learns it. Put its tests beside the others in
[`tests/`](tests): a `CHECK(...)` has to hold while compiling, and once more when it runs.

## Moving from CTRE

Change nothing but the include path, and your program runs on notre:

```cmake
target_link_libraries(your-program PRIVATE notre::ctre)   # instead of ctre::ctre
```

[`compat/`](compat) has `<ctre.hpp>` and `<ctre-unicode.hpp>` with the namespace `ctre`, the macros `CTRE_...` and the
literals. All 25 files of CTRE's own tests pass with it, in C++17 and C++20. It also takes the wrong patterns that CTRE
takes, such as `[z-a]`, so that no program stops compiling. When you are ready, include `<notre.hpp>` and say `notre::`.
Then they are errors.

## Contributing

`./check` does what CI does: format, single headers, all tests with sanitizers. It wants clang, CMake, Ninja and
[uv](https://docs.astral.sh/uv/). For another compiler or C++17:

```sh
cmake -B build -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_STANDARD=17 -DNOTRE_CXX_STANDARD=17
cmake --build build && ctest --test-dir build
```

The headers in `include/` are the source. `tools/single_header.py` makes the others. [AGENTS.md](AGENTS.md) has the
rules for changes, for people as well as for their machines.

## Credits and license

notre is a derivative work of [CTRE](https://github.com/hanickadot/compile-time-regular-expressions), Copyright (c) Hana
Dusíková and the CTRE contributors. The idea, the interface and the first version of all of this are theirs, and
[her talks](https://compile-time.re/) are the best way to understand how a compiler can do this at all. It is no
fork in GitHub's sense, so its history begins with a copy of CTRE. [NOTICE](NOTICE) has the details.

[Apache License 2.0 with LLVM Exceptions](LICENSE), the same as CTRE's. You can use it in closed programs, and the
exception means that a compiled program doesn't have to mention it.
