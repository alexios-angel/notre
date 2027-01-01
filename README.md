<h1 align="center">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset=".github/banner.png">
    <img src=".github/banner.gif" width="100%" alt="notre: regular expressions that your compiler reads, checks and turns into machine code. Each sign of (\d\d:\d\d) \w+ (\S+) ([45]\d\d) lights a pane of a rose window, and its light falls on 12:05, /dogs and 404 in a log.">
  </picture>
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

There is no regex engine in this program when it is finished, and no pattern either. The compiler has read the
pattern, checked it, and written the code that you would have written by hand on a very patient day. (Only
[a few kinds of patterns](#speed) still need an engine.)

<details>
<summary><b>You don't have to believe that.</b> Look at the machine code.</summary>

This is `notre::match<R"(\d\d)">(text)`, which asks whether a text is two digits. All of it, as clang compiles it:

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

</details>

## Why you may like it

- **A typo in a pattern doesn't compile.** You see it, with the place and the reason, and your users
  never do:

  ```text
  error: static assertion failed: notre: regex syntax error at position 5 (line 1, column 6)
    a(b|c
         ^ a ) is missing
  ```

- **It is fast.** Finding every match in 20 MB of Mark Twain, with clang, on one core, on average over
  16 patterns ([all of them](#speed)):

  ```text
  notre        ##################################################  13.7 GB/s
  PCRE2 (JIT)  #####                                                1.3 GB/s
  RE2          ###                                                  0.8 GB/s
  CTRE         #                                                    0.3 GB/s
  std::regex                                                        0.03 GB/s
  ```

- **It is right.** It finds what [PCRE2](https://www.pcre.org) finds, the library behind the regexes of
  PHP and `grep -P`. 60,000 answers for 2,500 patterns say so ([how](#right-answers)).
- **It is kind to your build.** Twenty patterns take less than two seconds. A long pattern takes longer, but it
  never explodes ([figures](#what-it-costs-to-compile)).
- **It works while compiling, too.** `static_assert(notre::match<"[a-z]+">("yes"));` is fine.
- **It is one header.** No dependencies, nothing to set up when your program starts, and most matches
  never ask for memory.

notre grew out of [CTRE](https://github.com/hanickadot/compile-time-regular-expressions) by Hana
Dusíková, who had the idea and made it work. Programs for CTRE [run on notre unchanged](#moving-from-ctre), and get
the right answer where [CTRE's is wrong](#what-differs-from-ctre).

**Contents:** [Start](#start-in-a-minute) | [Patterns](#patterns-in-a-minute) | [Examples](#learn-it-by-example) |
[Trouble](#when-something-is-wrong) | [Reference](#reference) | [Install](#install) |
[For experts](#for-experts) | [From CTRE](#moving-from-ctre) | [Contributing](#contributing)

## Start in a minute

1. Put `notre.hpp` beside your code. That is the whole library.

   ```sh
   curl -LO https://github.com/alexios-angel/notre/releases/latest/download/notre.hpp
   ```

2. Save this as `hello.cpp`:

```c++
#include "notre.hpp"
#include <iostream>

int main() {
  // The pattern goes into < >, the text into ( ). [0-9]+ means: digits, at least one.
  if (auto found = notre::search<"[0-9]+">("Agent 47 is late")) {
    std::cout << "Found " << found << "\n"; // Found 47
  } else {
    std::cout << "No number in there\n";
  }
}
```

3. Build and run it:

   ```sh
   c++ -std=c++20 hello.cpp -o hello && ./hello    # GCC, clang, Xcode
   cl /std:c++20 /EHsc hello.cpp && hello          # Visual Studio
   ```

The `20` matters: without it, many compilers say that "string literals can never be used in this context".
You can't have C++20? [C++17 works, too](#reference). You use CMake? See [Install](#install).

## Patterns in a minute

A pattern, also called regular expression or regex, describes how a text looks. Most characters in it stand for
themselves, and a few have a job:

| You write | It matches |
|---|---|
| `cat` | the text "cat" |
| `.` | any character |
| `[abc]` `[a-z]` | a set: one of these three, one from a to z |
| `[^0-9]` | one that is not in the set, so no digit |
| `\d` `\w` `\s` | a digit, a letter or digit or `_`, a space or tab or new line |
| `\n` | a new line |
| `a?` `a*` `a+` | one a or none, any number of them or none, at least one |
| `a{4}` `a{2,5}` | exactly four, two to five |
| `a+?` | at least one, but no more than it takes. A `?` does that behind `*` and `}`, too |
| `cat\|dog` | either of them |
| `(...)` | a group. It can be repeated as a whole, and you get its text |
| `^` `$` `\b` | the beginning, the end, the edge of a word |
| `\.` | a dot. The backslash takes the job away from `. * + ? ( ) [ ] { } \| ^ $ \` |

C++ has its own use for backslashes. As soon as there is one in a pattern, write it as a raw string, `R"(\d+)"`, and
nobody gets confused. What stands between `R"(` and `)"` is the pattern.

These are the patterns of Perl, PHP and many other places, so whatever you find about them helps you here.
[regular-expressions.info](https://www.regular-expressions.info/quickstart.html) teaches them from the beginning.

## Learn it by example

### Ask a question

```c++
std::cout << bool(notre::match<"[0-9]+">("2026")) << "\n";     // 1
std::cout << bool(notre::match<"[0-9]+">("in 2026")) << "\n";  // 0
std::cout << notre::search<"[0-9]+">("in 2026") << "\n";       // 2026
std::cout << notre::starts_with<"[a-z]+">("in 2026") << "\n";  // in
```

`match` wants the whole text to fit. `search` finds the first place that does. `starts_with` only looks
at the beginning.

What you get is true if there was a match, so it can stand in an `if`. When you print it you see its text, and you can
compare it with one: `found == "2026"`. For a string of your own there is `found.to_string()`, for a number
`found.to_number()`. (Don't write `int n = found;`. That is 1, for "yes, there was a match".)

### One thing to remember

A result points into your text and doesn't copy it. So the text has to live as long as the result does. When
`read_line()` gives you a `std::string`, then `auto found = notre::search<"[0-9]+">(read_line());` is wrong: that string
is gone before you look at `found`. Give it a name first:

```c++
std::string line = "room 101"; // or std::getline(std::cin, line);
auto found = notre::search<"[0-9]+">(line);

std::string number = found.to_string(); // a copy, which you can keep
std::cout << number << "\n"; // 101
```

### Take a text apart

Each pair of parentheses is a group, and out comes its text:

```c++
if (auto [all, year, month, day] = notre::match<R"((\d{4})-(\d\d)-(\d\d))">("1969-07-20"); all) {
  std::cout << day << "." << month << "." << year << "\n"; // 20.07.1969
}
```

The first name always gets the whole match, and the groups come behind it. The `; all` at the end asks whether there was
a match.

Groups can have names, and texts can become numbers:

```c++
auto url = notre::match<R"((?<host>[^:/]+):(?<port>\d+)(?<path>/.*))">("example.org:8080/cats");

std::cout << url.get<"host">() << "\n";                 // example.org
std::cout << url.get<"port">().to_number() + 1 << "\n"; // 8081
std::cout << url.get<3>() << "\n";                      // /cats
```

### Put it into a sentence

`std::format` and `std::print` take a match or a group for its text when you include `notre-format.hpp`. Do that in each
file where they get one:

```c++
#include "notre-format.hpp"
#include <iostream>

int main() {
  auto price = notre::search<R"((?<number>\d+) euros)">("only 12 euros");
  std::cout << std::format("{:.>6}", price.get<"number">()) << "\n"; // ....12
}
```

### Maybe it's there, maybe it isn't

`(?:...)` holds parts together like a group, but you don't get its text. With a `?` behind it, all of it can be missing.
A group in there is false then:

```c++
auto order = notre::match<R"((\w+)(?: x(\d+))?)">("tea"); // or "tea x3"

int cups = order.get<2>() ? order.get<2>().to_number() : 1;
std::cout << cups << "\n"; // 1
```

### Find them all

```c++
int sum = 0;
for (auto price : notre::search_all<R"(\$(\d+))">("tea $3, cake $5, boat $9000")) {
  sum += price.get<1>().to_number();
}
std::cout << sum << "\n"; // 9008
```

To know only how many there are, count them:

```c++
std::cout << notre::count<"an">("banana") << "\n"; // 2
```

### Put something else in its place

```c++
std::cout << notre::replace_all<R"((\d+)/(\d+)/(\d+))", "$3-$1-$2">("due 12/29/2026") << "\n"; // due 2026-12-29
```

`$1` is what the first group has matched, `$name` is the group with that name, `$0` the whole match, and `$$` a dollar.
The new text is read by the compiler, as the pattern is. With `$4` this wouldn't compile, because there is no such group.

You get a new `std::string`, so include `<string>` for it.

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

A piece can be empty: in `a,,b,` there are four.

`tokenize` gives matches that follow each other without a gap, and stops where none begins. That makes a lexer, the part
of a compiler that cuts a program into its words:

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

Spaces are tokens, too, if your text has any: put `|\s+` behind the others. `tokenize` doesn't complain when it stops
early. Add up the sizes of the tokens, and if the text has more than that, you know where it went wrong.

### Line by line

```c++
for (auto line : notre::multiline_search_all<".+">("name = Tom\nage=12\nwhat?\n")) {
  if (auto [all, key, value] = notre::match<R"((\w+)\s*=\s*(.+))">(line); all) {
    std::cout << key << " is " << value << "\n";
  } else {
    std::cout << "I don't understand: " << line << "\n";
  }
}
```

```text
name is Tom
age is 12
I don't understand: what?
```

In the functions that begin with `multiline_`, `.` stays in its line, and `^` and `$` are where a line begins and ends.

### Upper case, lower case

```c++
std::cout << notre::search<"hello", notre::case_insensitive>("Say HELLO") << "\n"; // HELLO
std::cout << notre::multiline_search<"^b.*$">("apple\nbanana\ncherry") << "\n";    // banana
```

`(?i)hello` and `(?m-s)^b.*$` say the same inside of the pattern.

### Make a pattern of parts

A part that you need more than once can have a name, and `+` puts parts and texts together:

```c++
constexpr ctll::fixed_string number = R"(\d+)";
std::cout << notre::search<number + "/" + number>("due 12/29") << "\n"; // 12/29
```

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

Your compiler has just read JSON. It took half a second. (For the documents of others take a library for JSON, though.
This one wants up to 1.6 kB of memory for each character.)

More to read and run is in [`examples/`](examples).

## When something is wrong

**Nothing compiles**, and the compiler says that "notre needs a newer C++", or that "string literals can never be used in
this context". Then it isn't in C++20 mode: add `-std=c++20`, `-std=c++2a` for GCC 9, or `/std:c++20` in Visual Studio. In
C++17 a pattern [is written in another way](#reference).

**The pattern doesn't compile.** GCC 14, clang 20 and newer ones show the place and the reason, as at the
top of this page. Older ones, and Visual Studio, only give the place, as in `problem_at_position<5>`.
Take the line with the mistake out, and with every compiler you can ask what is wrong:

```c++
static_assert(!notre::valid<"a(b|c">);
std::cout << notre::error_message<"a(b|c">() << "\n";
```

```text
notre: regex syntax error at position 5 (line 1, column 6)
  a(b|c
       ^ a ) is missing
```

The position counts from 0, the column from 1. A place behind the last character means that something is missing at the
end.

**It compiles, but finds nothing.**

- `match` wants the whole text to fit. Did you mean `search`?
- `"\d"` in an ordinary string isn't what you mean. Write `R"(\d)"`.
- `$` is the very end of the text, and `.` also matches a new line. For texts with lines take the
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
  anchor $ (end, or of a line in multiline mode)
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
| `count` | how many matches there are |
| `replace_all<pattern, new text>` | a `std::string` with the new text in the place of each match |
| `split` | a range of the pieces between the matches |
| `tokenize` | a range of matches that follow each other without a gap |
| `iterator` | an iterator over all matches. Its end is `notre::sentinel` |
| `valid<pattern>` | whether the pattern is right, as a `bool` |
| `error_message<pattern>()` | what is wrong with it, as a text |
| `error_info<pattern>()` | the same in parts: `kind`, `position`, `line`, `column`, `reason` |
| `debug::dump_ast<pattern>()` | how notre has read it |

- `match`, `search`, `starts_with`, `search_all`, `count`, `replace_all`, `split`, `tokenize` and `iterator` have a twin
  for texts with lines, such as `multiline_search`.
- They are objects, so you can give them names and pass them around:
  `constexpr auto is_word = notre::match<"[a-z]+">;`
- A **text** can be a `const char *`, a `std::string`, a `std::string_view`, a `std::vector<char>`, a
  `std::deque<char>`, anything else with `begin()` and `end()`, or a pair of iterators. `char`, `wchar_t`,
  `char8_t`, `char16_t` and `char32_t` will do.
- In the new text of `replace_all`, `$1` and `${1}` are a group, and so are `$name`, `${name}` and `$<name>`. `$0` and
  `$&` are the whole match, and `$$` is a dollar. All else stands for itself, a backslash too. A group that isn't part of
  the match gives nothing.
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
| `to_number<int>()` | the number that it says, or 0 if it says none, or one that is too big for an `int`. A `+` in front of it isn't read. `to_number<int>(16)` reads hexadecimal digits |
| `to_optional_view()`, `to_optional_string()`, `to_optional_number<int>()` | the same as a `std::optional`, which is empty if the group took no part |
| `size()`, `data()`, `begin()`, `end()` | what you expect |
| `result == "text"`, `out << result` | these work, too |

All of them work while compiling, too. `to_string()` needs C++20 for that, and `to_number<double>()` reads up to 15
digits there:

```c++
constexpr auto address = notre::match<R"((.+):(\d+))">("localhost:8080");
static_assert(address.get<2>().to_number() == 8080);
```

A `std::deque` has its text in pieces, so nothing can point to all of a match. There `data()`, `to_view()` and
`to_optional_view()` don't compile, and all others are right. C++17 and GCC 9 can't tell, so with them these three
compile, but read the wrong memory. If a text of your own lies in one piece, its iterators have to say so in C++20:
`using iterator_concept = std::contiguous_iterator_tag;`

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
| | `(?x)` | space and line ends in the pattern mean nothing, and `#` begins a comment. `\ ` and `[ ]` are a space |
| | `(?xx)` | the same, and blanks in sets mean nothing, either |
| | `(?^)` | puts off `i`, `m`, `s`, `n` and `x` |

An option in the pattern counts from there to the end of its group. `(?im-s)` puts two on and one off, and in
`(?i:hello) world` only the first word can have other cases.

`(?x)` is for patterns that somebody else has to read, or you in a year:

```c++
constexpr auto date = notre::match<R"((?x)
  (?<year>  \d{4} ) -
  (?<month> \d{2} ) -   # 01 to 12, but notre doesn't check that
  (?<day>   \d{2} )
)">;
std::cout << date("2026-12-29").get<"month">().to_view() << "\n"; // 12
```

</details>

<details>
<summary><b>Syntax</b></summary>

notre reads the syntax of Perl and PCRE2. What it can't read is an error, never a guess.

| Characters | |
|---|---|
| `\n` `\r` `\t` `\f` `\e` `\a` `\0` | line feed, carriage return, tab, form feed, escape, bell, zero |
| `\x41` `\x{1F600}` `\u0041` `\o{101}` `\101` `\N{U+41}` `\cA` | by number, and Ctrl-A |
| `\d` `\w` `\s` `\h` `\v` and `\D` `\W` `\S` `\H` `\V` | digits, words, space, space in a line, line ends, and their opposites |
| `\Q1+1=2?\E` | the text between the two as it is, although `+` and `?` mean something elsewhere |
| `.` `\N` | any character, any but a line end |
| `\X` | what people take for one character: a letter with its accents, a flag, a family. See [Unicode](#unicode) |
| `\R` | a line end of any kind. `\r\n` is one, not two |
| `[a-z_]` `[^a-z]` `[\d\-]` | sets |
| `[[:^alpha:]_]` | sets with POSIX's names, here all but letters, and `_`. Without the `^` it is letters |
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
| `(?i)` `(?m)` `(?s)` `(?n)` `(?U)` `(?x)` `(?xx)` `(?-i)` `(?im-s)` `(?^)` | options |
| `(?i:...)` `(?s-i:...)` | options for this group only |
| `(?#...)` | a comment |
| `(?C1)` `(?C'name')` | a callout |

</details>

<details>
<summary><b>Unicode</b></summary>

### Unicode

A `char8_t` text is read as UTF-8, character by character. For `\p{...}` and `\X` take `notre-unicode.hpp` instead of
`notre.hpp`. If you forget it, the compiler reminds you.

```c++
std::cout << bool(notre::match<".{6}">("Zürich")) << "\n";   // 0
std::cout << bool(notre::match<".{6}">(u8"Zürich")) << "\n"; // 1

std::u8string_view city = notre::search<R"(\p{Greek}+)">(u8"I'd love to see Αθήνα!");
std::cout.write(reinterpret_cast<const char *>(city.data()), city.size()) << "\n"; // Αθήνα
```

Zürich has six characters in seven bytes, and only `u8` says that they belong together. The same goes for a
`std::string`, so if yours has UTF-8 in it, say so:

```c++
std::string text = "Smörgåsbord"; // from a file, for example
std::u8string letters(text.begin(), text.end());
std::cout << notre::search<R"(\p{L}+)">(letters).size() << "\n"; // 13
```

`size()` counts bytes, and `to_view()` gives a `std::u8string_view`. If you don't want a copy, all compilers here also take
`std::u8string_view(reinterpret_cast<const char8_t *>(text.data()), text.size())`.

People don't count like Unicode. An é may be a letter and an accent, and a flag is always two characters. `.` takes them
one by one, and `\X` takes together what belongs together. So `\X{1,20}` is a name with up to 20 letters, whatever they
are made of:

```c++
const std::u8string_view text = u8"e\u0301\U0001F1EC\U0001F1F7"; // an é, and the flag of Greece
std::cout << bool(notre::match<R"(\X{2})">(text)) << "\n"; // 1
std::cout << bool(notre::match<".{4}">(text)) << "\n";     // 1
```

- A pattern with letters beyond ASCII has to be `u8"é"`, `u"é"`, `U"é"` or `L"é"`. In `"é"` each byte counts as a
  character, unless you define `NOTRE_STRING_IS_UTF8` in all files of your program. That is for patterns only: `"é"` then
  matches é in a `char8_t` text, and no longer the two bytes in a `char` text.
- A text is read as UTF-8 when it is `char8_t` in one piece: `u8"..."`, `std::u8string`, `std::u8string_view`,
  `std::vector<char8_t>`. Two iterators, or a `std::deque`, give one byte after the other.
- In a `char16_t` text a character beyond U+FFFF, such as an emoji, counts as two. `char32_t` has no such trouble.
- C++17 has no `char8_t`. GCC and clang have it there with `-fchar8_t`.
- The properties are those of Unicode 17, as in PCRE2 10.50: general categories (`L`, `Lu`), scripts (`Greek`), classes
  for bidirectional text (`bidi_class=AL`), and yes-or-no properties (`Emoji`, `Alphabetic`). Capitals, spaces, `_` and
  `-` make no difference in a name.
- `(?i)` knows the letters of all alphabets: `(?i)é` matches É, and `(?i)σ` matches Σ and ς. In a `char` text, where each
  byte is a character, it knows those of ASCII. A letter of ASCII is never the same as one beyond it, so `(?i)k` doesn't
  match U+212A, the sign for Kelvin.
- `\w`, `\d`, `\s` and `\b` know only ASCII, as in PCRE2 without its `UCP` option.
- Wrong UTF-8 in a text reads as U+FFFD, one for each broken piece, as in browsers and in Python. What comes behind it is
  read as usual, so a broken byte can't hide a word from you. And the bytes `C0 AF`, a forbidden way to write a slash,
  aren't a slash.

</details>

<details>
<summary><b>Callouts</b></summary>

### Callouts

`(?C'name')` calls a function of yours in the middle of a match. It can watch, or it can say no, and then
notre looks for another way:

```c++
constexpr auto at_most_two = [](const auto &here) { return here.position - here.match_start <= 2; };
using limit = notre::with_callouts<ctll::callout<"limit", at_most_two>>;

std::cout << notre::search<"[0-9]+(?C'limit')", limit>(std::string_view("year 2026")) << "\n"; // 20
```

- The function gets a `notre::callout_data`: `number`, `name`, `subject`, `position`, `match_start`. It gives a
  `bool`, a `notre::callout_result`, or nothing at all.
- `(?C7)` belongs to `ctll::callout<7, function>`.
- For names that are only known at run time, give `with_callouts` a type with a static function `callouts()`
  that returns a `ctll::map`, as in [`examples/callouts.cpp`](examples/callouts.cpp).
- They need C++20 and can't be in a look-behind. Without a function they do nothing.
- The text has to be a `std::string`, a `std::string_view` or something else in one piece whose end is known. A plain
  `"..."` and UTF-8 don't work with them yet.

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

<details>
<summary><b>Macros</b></summary>

You need none of them. If you define one, define it before `#include "notre.hpp"`, and alike in all files of your
program.

| Macro | What it does |
|---|---|
| `NOTRE_STRING_IS_UTF8` | `"..."` as a pattern is UTF-8, and not one character for each byte |
| `NOTRE_ENABLE_LITERALS` | lets GCC have `"..."_notre` in C++17 |
| `NOTRE_VERBOSE_ERRORS` | shows the line and column of a mistake, too, where the compiler can't show the pattern itself |
| `NOTRE_MAX_CONSTEXPR_STEPS` | how many steps a match may take while compiling, before notre stops the compiler |
| `NOTRE_NO_SIMD` | no SIMD instructions: a search looks at one place after the other |

</details>

## Install

| You have | You do |
|---|---|
| nothing | take `notre.hpp` from the [newest release](https://github.com/alexios-angel/notre/releases/latest), or `notre-unicode.hpp` for `\p{...}` and `\X`. For `std::format` take `notre-format.hpp`, too |
| CMake | see below |
| Debian, Ubuntu | take the `.deb` from there and `sudo apt install ./libnotre-dev_4.2.0_all.deb`. Then `find_package` and `pkg-config` know notre |
| `pkg-config` | `c++ -std=c++20 $(pkg-config --cflags notre) main.cpp` |
| Conan 2 | `conan create .` in a clone, and then require `notre/4.2.0`. CMake finds it as `notre::notre` |
| C++23 modules | see below, too. Tested with CMake 3.31.8 to 4.5, GCC 16 and clang 23, which all can `import std` |

```cmake
include(FetchContent)
FetchContent_Declare(notre GIT_REPOSITORY https://github.com/alexios-angel/notre GIT_TAG v4.2.0)
FetchContent_MakeAvailable(notre)
target_link_libraries(your-program PRIVATE notre::notre)
```

`add_subdirectory(notre)` does the same with a copy of your own. After `cmake --install`,
`find_package(notre REQUIRED)` finds it. notre asks CMake for C++20. For C++17 put
`set(NOTRE_CXX_STANDARD 17 CACHE STRING "")` before these lines.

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
| GCC | 9 and later | 9 and later |
| clang, with libstdc++ or libc++ | 14 and later | 14 and later |
| Xcode | 16 and later | 16 and later |
| Visual Studio | no | 2019 16.11 and later (MSVC 14.29) |

[CI](.github/workflows/ci.yml) builds and runs all tests with them, and with the newest GCC, clang and Visual Studio as C++26,
too. Two of them are special:

- GCC 9 calls C++20 `-std=c++2a`.
- MSVC 14.29 needs `/GF` when a `constexpr` result points into a string literal, or the program may read the wrong copy of
  it. `/O2` includes that, and with CMake notre asks for it.

## For experts

### Speed

Measured on an AMD EPYC 9R14 (AWS c7a.xlarge), one core, with `-O3 -std=c++20`, against PCRE2 10.50 with its JIT,
RE2 of December 2026 and CTRE 3.11.0. A search finds every match in 20 MB of Mark Twain's works. All
libraries were asked for the same matches.

| Search, GB/s | CTRE | notre | PCRE2 | RE2 |
|---|---:|---:|---:|---:|
| clang 23, geometric mean of 16 patterns | 0.31 | **13.66** | 1.31 | 0.83 |
| GCC 16 | 0.54 | **15.64** | 1.31 | 0.83 |

With `-mavx2`, notre looks at 32 places at once instead of 16, and gets to 23 GB/s with either compiler. AVX-512
(`-march=x86-64-v4`) is as fast there, and takes a third off the time for a search in a text of up to 200 characters.

MSVC makes slower code. On GitHub's machines, [tools/speed.cpp](tools/speed.cpp) measures 1.6 to 5.5 GB/s for eight
patterns with MSVC 14.4, and 7 to 18 ns for a short text.

<details>
<summary>All 16 patterns</summary>

| Pattern, clang 23, GB/s | CTRE | notre | PCRE2 | RE2 |
|---|---:|---:|---:|---:|
| `Twain` | 1.75 | 22.10 | **25.54** | 14.64 |
| `(?i)Twain` | 1.04 | 21.13 | **21.59** | 3.19 |
| `[a-z]shing` | 0.41 | **19.41** | 0.28 | 0.70 |
| `Huck[a-zA-Z]+\|Saw[a-zA-Z]+` | 0.95 | **22.05** | 16.77 | 0.70 |
| `\b\w+nn\b` | 0.12 | **17.24** | 0.30 | 0.70 |
| `[a-q][^u-z]{13}x` | 0.19 | **19.52** | 0.19 | 0.22 |
| `Tom\|Sawyer\|Huckleberry\|Finn` | 0.51 | **12.13** | 7.76 | 0.70 |
| `(?i)Tom\|Sawyer\|Huckleberry\|Finn` | 0.55 | **7.23** | 0.43 | 0.69 |
| `.{0,2}(Tom\|Sawyer\|Huckleberry\|Finn)` | 0.03 | **11.94** | 0.12 | 0.69 |
| `.{2,4}(Tom\|Sawyer\|Huckleberry\|Finn)` | 0.03 | **12.06** | 0.13 | 0.69 |
| `Tom.{10,25}river\|river.{10,25}Tom` | 0.74 | **16.70** | 7.09 | 0.70 |
| `[a-zA-Z]+ing` | 0.05 | **6.17** | 0.35 | 0.51 |
| `\s[a-zA-Z]{0,12}ing\s` | 0.11 | **5.31** | 0.25 | 0.55 |
| `([A-Za-z]awyer\|[A-Za-z]inn)\s` | 0.32 | **15.23** | 0.28 | 0.70 |
| `["'][^"']{0,30}[?!\.]["']` | 0.58 | **8.89** | 3.07 | 0.67 |
| `[0-9]+` | 1.79 | **23.39** | 19.37 | 0.67 |

For the eighth one CTRE finds 61 matches fewer than the others, because its `(?i)` ends at the first `|`.

</details>

With short texts, getting started is most of the work. These are nanoseconds for one `match()` of a text such
as a date, an address or a number, on average over 20 patterns:

| | CTRE | notre | PCRE2 | RE2 | `std::regex` |
|---|---:|---:|---:|---:|---:|
| clang 23 | 32.5 | **5.4** | 39.9 | 59.3 | 292 |
| GCC 16 | 10.1 | **5.3** | 43.8 | 59.0 | 622 |

A lexer that cuts 10 MB of code into 5.5 million tokens with `tokenize` takes 8 ms with clang and 24 ms with GCC.

Another compiler and another computer give other figures. [tools/speed.cpp](tools/speed.cpp) prints them for a few
patterns.

**Where notre is slow.** Some patterns don't become code yet, and a small interpreter matches them:

- loops whose rounds can match in several ways, when what comes next wants one of them: `(?:[a-z]+ ?)+ing`
- calls such as `(?R)`, conditions, callouts, `\K`, and look-behinds of no fixed length
- back-references that stand in their own group or before it, such as `(a|b\1)+`
- patterns with more than 300 parts

A search asks it only where a match can begin. So `Tom\K \w+` still gets 19 GB/s with clang and 25 with GCC. But where a
match can begin nearly everywhere, as with `(a|b\1)+`, these patterns get 10 to 140 MB/s, and PCRE2's JIT 150 MB/s to
2 GB/s. Callouts and patterns with more than 300 parts are tried at every place. And a recursion that looks for an end
that isn't there reads all the rest of the text: `(\((?:[^()]|(?1))*\))` does that at each `(` that nobody closes, and gets
3 MB/s in Mark Twain's works, where PCRE2's JIT stops with an error.

**UTF-8 is as fast, as long as a search knows a letter to look for.** The figures above are for `char`. In a `char8_t` text
notre finds `Twain` at 25 GB/s with clang and 32 with GCC, `[0-9]+` at 22 and 25, and `привет` at 26 and 27. It goes
through an English text at 18 GB/s when it looks for `[а-я]+`, and at 31 to 39 when it looks for `[“”]`. In a Russian text
nearly every letter is a hit, and `[а-я]+` gets 0.7 to 0.8 GB/s. Where a first character can be ASCII or anything else, as
with `.`, it goes from character to character, too: `[^,]*,` gets 1.5 GB/s, and `.{0,2}(Tom|Sawyer|Huckleberry|Finn)` 0.1
to 0.2.

### Texts from strangers

Somebody may send your program a text that keeps it busy. Many regex engines try all ways to match, and with `(a+)+b` on
a million a's they would still be busy when the sun goes out. notre sees while compiling that another way can't help
there, and a `match` takes 0.3 ms. In `(?:[a-z]+ ?)+ing` it can help, so notre remembers where the loop has failed. For a
million letters that takes 0.1 seconds, and for two million twice as long.

It can't always do that, and there is no limit of steps as in PCRE2. So take care with these:

| Pattern | Text | Takes | Better |
|---|---|---|---|
| `\((?:[^()]+\|(?R))*\)`: a loop with a call, a back-reference or a condition in it, and another loop inside | `(aaa...a()`, 25 characters | 1 s, and with each character twice as long | `\((?:[^()]++\|(?R))*\)`, which gives nothing back: 6 ms for a million characters |
| `(?:\r?\n)+$`: a `search` for a loop that repeats more than one character, and then something that is rarely there | 50,000 line ends and an x | 5.6 s, and four times as long for twice the text | `(?<![\r\n])(?:\r?\n)+$`, which begins only where the line ends begin: 0.2 ms |
| `(a\|aa)+b`: a `match` for a loop that the interpreter has to remember | a million a's | 0.5 s, and 400 MB of memory | `a+b` |
| `(\d\|(?1)\+(?1))`: a group that calls itself on both sides of something | `1+1+...+1x`, 28 characters | 0.8 s, and with each number three times as long | `\d(?:\+\d)*`, a loop: 0.3 ms for a million characters |

If there is no memory left, the program ends. The simplest protection is a limit for the length of such texts.

### What it costs to compile

Seconds and megabytes for one file, with `-O2` on the same machine:

| | clang, CTRE | clang, notre | GCC 16, CTRE | GCC 16, notre |
|---|---:|---:|---:|---:|
| only the header | 0.4 s, 118 MB | 0.3 s, 108 MB | 0.4 s, 91 MB | 0.3 s, 75 MB |
| a pattern for e-mail addresses | 0.7 s, 154 MB | 0.4 s, 129 MB | 0.7 s, 140 MB | 0.5 s, 100 MB |
| 20 patterns | 10.2 s, 592 MB | **1.7 s, 162 MB** | 7.6 s, 508 MB | **1.9 s, 199 MB** |
| `word\|word\|...`, 150 words | 42 s, 3,566 MB | **0.6 s, 130 MB** | 47 s, 2,335 MB | **0.9 s, 113 MB** |
| one pattern of 500 characters | gave up at 4 GB | **0.8 s, 144 MB** | not done after 2 minutes | **0.9 s, 136 MB** |

The work grows with the length of a pattern, never with a power of it. [tools/bombs.py](tools/bombs.py) builds programs
that are made to keep a compiler busy, such as a pattern of 4,000 characters, 300 groups in each other, and 100 patterns
in one file. With GCC 9 to 16 and clang 14 to 23 none takes more than 8 seconds or 340 MB, and with MSVC none takes more
than 22 seconds or 610 MB.

### Right answers

A regex library that is fast and wrong is only wrong. So notre is compared with PCRE2 10.50, for each pattern in every
way that a program can ask: whole text, beginning, anywhere, all matches, all groups, while compiling and at run
time.

| | 1,500 random patterns | 1,237 patterns of PCRE2's own tests |
|---|---|---|
| CTRE 3.11.0 | reads 1,480, 1,823 wrong answers | reads 648, 401 wrong answers |
| notre | reads 1,500, no wrong answer in 53,569 | reads 1,012, no wrong answer in 7,203 |

What notre doesn't read is an error while compiling, because the pattern uses
[syntax that notre doesn't have](#what-differs-from-pcre2). Fuzzers with sanitizers go on where these tests end.

### Limits

- The compiler has to know the pattern. If your users type it in, take PCRE2 or RE2.
- Each pattern becomes code, one or two kB of it on average.
- A pattern can be long. With its own limits clang takes about 17,000 characters of a mix and 48,000 of plain words, GCC 16
  three times as many. For more, raise the limits as in the next line.
- While compiling, a match may take 15,000 steps with clang and MSVC and 50,000 with GCC, because the compilers have
  limits, too. A simple loop takes about six for each character, so that is enough for 2,000 characters with clang and
  5,000 with GCC. For more, define `NOTRE_MAX_CONSTEXPR_STEPS`, and raise the compiler's limit: `-fconstexpr-steps=...` for
  clang, `-fconstexpr-ops-limit=...` and `-fconstexpr-loop-limit=...` for GCC, `/constexpr:steps...` for MSVC.
- Most patterns need no memory from the heap, and take time that grows with the text. [Not all](#texts-from-strangers): the
  exceptions there, rows such as `a*a*a*b`, and texts that have no index, such as a `std::list`, can take longer.
- Any number of threads can use a pattern at once, because notre keeps nothing between two calls. It works without
  exceptions and RTTI.
- One file can't include CTRE and notre, as both have a namespace `ctll`. Two files of one program can, as tests with GCC
  and clang show, although the C++ standard doesn't promise it.
- A result points into your text. Keep the text, and don't change it, for as long as you use the result.
- `\b`, look-behinds and, in texts with lines, `^` look at the character before a place. A text that can only be
  read forwards, such as a `std::forward_list`, can't show them that, and the compiler says so.
- Define notre's macros alike in all files of a program. The files may have different standards and, if you let the
  compiler optimize, different `-m` flags.

### What differs from PCRE2

notre starts with the two options `DOTALL` and `DOLLAR_ENDONLY`, so `.` matches a line end and `$` only the very end.
In multiline mode both are off, and `MULTILINE` is on. A line ends with `\n`, and with nothing else.

**What notre doesn't read yet:**

- `[[:<:]]` and `[[:>:]]`
- everything that begins with `(*`: verbs such as `(*SKIP)`, and long names such as `(*positive_lookahead:...)`
- sets that are calculated from others, `(?[...])`
- looks that can be tried again in another way, `(?*...)` and `(?<*...)`
- callouts with other quotes than `'` and `"`, or in front of a condition's look, as in `(?(?C1)(?=a)b|c)`
- `\C`, two groups with one name after `(?J)`, and letters beyond ASCII in the names of groups
- calls that hand groups back, as in `(?1(2))`, and conditions that ask for PCRE2's version, as in `(?(VERSION>=10.47)a|b)`
- `` $` ``, `$'`, `$_`, `$+` and `$*MARK` in the new text of `replace_all`

Each of them is an error that names the place.

**What it does otherwise:**

- `\X` follows the rules in PCRE2's manual. PCRE2 10.50 itself breaks two of them, for a mark behind a flag and for a
  picture behind U+0600, and when `\X+` goes back, it gives back a whole row of flags at once.
- With `(?i)` a letter of ASCII is never the same as one beyond it, as with PCRE2's option `(?r)`. Without that option PCRE2
  takes U+212A for a `k` and U+017F for an `s`.
- A group can call itself before it has taken a character, as in `(?<sum>\d+|(?&sum)\+\d+)`, which takes `1+2+3`. The ways
  that don't need the call have to come first. Where PCRE2 gives the error that a call never ends, it just doesn't match
  here.
- Wrong UTF-8 is read as U+FFFD, which `.` takes. PCRE2 gives an error, or with `PCRE2_MATCH_INVALID_UTF` never takes it.
- When a new text has a group that isn't part of the match, PCRE2 gives an error, unless you ask it not to.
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
| `.` | `std::u8string(u8"é")` | a `std::u8string` is UTF-8, as its view is |
| `.<b>` | the byte `F0`, then `<b>`, as UTF-8 | a broken character doesn't swallow the next ones |

And `a?` gives CTRE's `search_all` the same empty match for ever, where it doesn't begin with a match. In UTF-8 CTRE also
reads outside of some texts: of a view into a longer one, and of one that begins or ends with a part of a character (its
issues [371](https://github.com/hanickadot/compile-time-regular-expressions/issues/371) and
[372](https://github.com/hanickadot/compile-time-regular-expressions/issues/372)). The other way round, only CTRE takes the
bytes `C0 AF` in UTF-8 for a `/`.

**Fewer surprises.** `[z-a]`, `[^]`, `a{2,1}`, `a{1,0}`, `^*`, `[:^digit:]` outside of a set, and two groups with one name
are errors. CTRE takes them all, and then they match nothing, or something odd.

**More syntax:** calls `(?1)` and `(?R)`, conditions `(?(1)a|b)`, `(?(DEFINE)...)`, `(?|...)`, `\K`, `\G`, comments,
callouts, `(?P<name>...)`, `(?'name'...)`, `\k<name>`, `\o{101}`, `\cA`, `\Q...\E`, `{,3}`, `\X`, `\R`, and
characters that need no backslash because there is no doubt, as in `[a-]` or `a{`.

**More letters:** `(?i)` knows upper and lower case beyond ASCII, too.

**More help:** messages with the place of a mistake, `valid`, `error_message`, `error_info` and `dump_ast`. And grammars of
your own for `ctll::parser` work in C++17, too, when a rule begins with the character that comes next.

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

1. The **reader** (`reader.hpp`, `group_reader.hpp`, `set_reader.hpp`) is an ordinary `constexpr` function. It goes through the text
   once and writes nodes into arrays. CTRE makes types and instantiates templates for each character, and that is
   where its compile time goes.
2. While compiling, the **machine** (`machine.hpp`) walks over this table and matches. It keeps its own stack, so the
   compiler's limit for recursion doesn't matter, and it remembers where a loop has failed, so a hostile pattern
   can't keep it busy for ever.
3. For run time, the **plan** (`plan.hpp`, `part_plan.hpp`) says for each node how long its matches are, with which
   characters they begin and end, whether it can match in one way or in several, and whether its neighbours could want
   the same characters. Where they can't, a loop never has to give anything back, and neither where a loop around it
   would only take the same again.
4. The **matcher** (`compiled.hpp`) makes code of it: a few functions that are templates over the number of a node,
   which the compiler inlines into each other.
5. The **finder** (`needles.hpp`, `finder.hpp`) knows which characters every match has to have, and which of them are
   rare in texts. For `[a-z]shing` it looks for a g four places behind an s, at 16 places at once or at 32 with
   `-mavx2`, and the matcher or the machine only sees what is left.
6. CTRE's **types** (`ast.hpp`) are made only when somebody asks for them.

Where a wrong answer would be possible, notre takes the slower way. That is why some loops go to the machine at run
time, too.

### How to extend it

<details>
<summary>New syntax, and new parts of a pattern</summary>

Most new syntax is a new way to write something that the table can already hold. Then the reader is the only place
to change. This is all of `\R`, which stands for `(?>\r\n|\v)`:

```cpp
// reader.hpp, in read_escape()
case U'R':
  add_line_break();
  return;

constexpr void add_line_break() {
  out.begin(part::atomic);
  out.add_text(U'\r');
  out.add_text(U'\n');
  out.next_branch();
  const auto which = static_cast<char32_t>(char_class::vertical);
  out.add_bare_set({item_kind::escape, false, which, 0});
  out.end();
}
```

A new option such as `(?x)` is a line in `mode_words.hpp`, and a question about its bit where it changes something.

Something really new needs a part of its own, as `\X` has one:

1. `pattern.hpp` names it: `part::cluster`.
2. `lengths.hpp` and `plan.hpp` say how long it can be, and with which characters it begins.
3. `machine.hpp` matches it, with `take_cluster()` from `clusters.hpp`.
4. `ast.hpp` gives it a type, and `debug.hpp` a name for people.
5. `simple_parts.hpp` makes fast code of it. That can wait: when `choose()` in `plan.hpp` says `way::unknown`, the pattern
   goes to the machine at run time, too. So a new part is right first, and gets fast later.

Put the tests beside the others in [`tests/`](tests): a `CHECK(...)` has to hold while compiling, and once more when it
runs.

</details>

## Moving from CTRE

Change nothing but the include path, and your program runs on notre:

```cmake
target_link_libraries(your-program PRIVATE notre::ctre)   # instead of ctre::ctre
```

[`compat/`](compat) has `<ctre.hpp>` and `<ctre-unicode.hpp>` with the namespace `ctre`, the macros `CTRE_...` and the
literals. All 25 files of CTRE's own tests pass with it, in C++17 and C++20. It also takes the wrong patterns that CTRE
takes, such as `[z-a]`, so that no program stops compiling. When you are ready, include `<notre.hpp>` and say `notre::`.
Then they are errors. Some results change, too: those where [CTRE is wrong](#what-differs-from-ctre).

`compat/` comes with a clone, with CMake and with the packages, but not with the single header.

## Contributing

`./check` does what CI does. It looks at the format, the generated files and the code in this README, tries patterns that
are made to keep a compiler busy, and runs all tests with sanitizers. It wants clang, CMake 3.25 or newer, Ninja and
[uv](https://docs.astral.sh/uv/). The tests run with [GoogleTest](https://github.com/google/googletest), which CMake
downloads. For another compiler or C++17:

```sh
cmake -B build -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_STANDARD=17 -DNOTRE_CXX_STANDARD=17
cmake --build build && ctest --test-dir build
```

The version numbers go on from CTRE's. What works with one 4.x works with every later 4.x, unless it was a wrong answer that
worked. One person maintains notre, so there is no promise of support, but
[issues](https://github.com/alexios-angel/notre/issues) are read: questions, wrong matches, and texts that crash a program or
keep it busy.

The headers in `include/` are the source. `tools/single_header.py` makes the others. [AGENTS.md](AGENTS.md) has the
rules for changes, for people as well as for their machines.

## Credits and license

notre is a derivative work of [CTRE](https://github.com/hanickadot/compile-time-regular-expressions), Copyright (c) Hana
Dusíková and the CTRE contributors. The idea, the interface and the first version of all of this are theirs, and
[her talks](https://compile-time.re/) are the best way to understand how a compiler can do this at all. It is no
fork in GitHub's sense, so its history begins with a copy of CTRE. [NOTICE](NOTICE) has the details.

[Apache License 2.0 with LLVM Exceptions](LICENSE), the same as CTRE's. You can use it in closed programs, and the
exception means that a compiled program doesn't have to mention it.
