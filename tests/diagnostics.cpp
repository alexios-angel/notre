// What notre says about a pattern: what is wrong with it, and how it was read.
#include "check.hpp"
#include <gtest/gtest.h>
#include <notre-unicode.hpp>
#include <string>
#include <string_view>

using namespace std::string_view_literals;

#if NOTRE_CNTTP_COMPILER_CHECK

// ---------------------------------------------------------------------------
// valid<> : a bool, never a hard error (the counterpart to match<>())
// ---------------------------------------------------------------------------
CHECK(notre::valid<"[a-z]+">);
CHECK(notre::valid<"(a|b)*c">);
CHECK(notre::valid<"\\d{2,4}">);
CHECK(!notre::valid<"a(b|c">);     // unclosed group
CHECK(!notre::valid<"[a-">);       // unclosed class
CHECK(!notre::valid<"a{2,1}b\\">); // trailing backslash

// ---------------------------------------------------------------------------
// error_info<> : kind, byte offset, line and column
// ---------------------------------------------------------------------------
CHECK(notre::error_info<"[a-z]+">().ok());
CHECK(notre::error_info<"[a-z]+">().kind == notre::error_kind::none);

constexpr auto unclosed = notre::error_info<"a(b|c">();
CHECK(!unclosed.ok());
CHECK(unclosed.kind == notre::error_kind::syntax);
CHECK(unclosed.position == 5);
CHECK(unclosed.line == 1 && unclosed.column == 6);
CHECK(notre::to_string(unclosed.kind) == "syntax error"sv);

// a pattern ends with a mistake where it can't be decoded
CHECK(notre::valid<u"ab\u0416">);
CHECK(!notre::valid<u"ab\xD83Dz">);
CHECK(notre::error_info<u"ab\xD83Dz">().position == 2);
CHECK(!notre::valid<u"\xD83D">);
CHECK(notre::error_info<u"a(b\xD83D)">().position == 3);

// a multi-line pattern (extended mode style) resolves line/column
constexpr auto ml = notre::error_info<"abc\n[x-">();
CHECK(ml.kind == notre::error_kind::syntax);
CHECK(ml.line == 2 && ml.column == 4);

// ---------------------------------------------------------------------------
// error_message<> : the rendered diagnostic with a caret ("" when valid)
// ---------------------------------------------------------------------------
CHECK(notre::error_message<"[a-z]+">() == ""sv);
CHECK(notre::error_message<"a(b|c">() ==
      "notre: regex syntax error at position 5 (line 1, column 6)\n"
      "  a(b|c\n"
      "       ^ a ) is missing"sv);

// the queries ignore any arguments, so match<P>(args...) can be debugged
// by swapping in error_message<P>(args...) / error_info<P>(args...)
CHECK(notre::error_message<"a(b|c">("some subject") ==
      notre::error_message<"a(b|c">());
CHECK(notre::error_info<"a(b|c">("subject").column == 6);
CHECK(notre::error_info<"a(b|c">("ab"sv.begin(), "ab"sv.end()).kind ==
      notre::error_kind::syntax);

// ---------------------------------------------------------------------------
// dump_ast<> : the compiled atom tree (the "what did my regex become" tool)
// ---------------------------------------------------------------------------
CHECK(notre::debug::dump_ast<"a|b">() == "alternation\n"
                                         "  character 'a'\n"
                                         "  character 'b'\n"sv);
CHECK(notre::debug::dump_ast<"\\X">() == "grapheme cluster \\X\n");
CHECK(notre::debug::dump_ast<"x+">() == "+ (one or more) greedy\n"
                                        "  character 'x'\n"sv);

// quantifier flavours are distinguished
CHECK(notre::debug::dump_ast<"a*?">().find("* (zero or more) lazy") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<"a++">().find("+ (one or more) possessive") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<"a{3}">().find("{3} (exactly 3) greedy") !=
      std::string_view::npos);

// named captures, back-references, anchors, look-around, boundaries
CHECK(notre::debug::dump_ast<"(?<yr>[0-9]+)">().find("capture #1 <yr>") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<"(a)\\1">().find("back-reference \\1") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<"^ab$">().find(
          "anchor ^ (begin, or of a line in multiline mode)") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<"^ab$">().find(
          "anchor $ (end, or of a line in multiline mode)") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<"(?=x)">().find("lookahead (?=...)") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<"\\bword\\b">().find("word boundary \\b") !=
      std::string_view::npos);
// \B is boundary<negative_set<word_chars>> - labelled, not dumped as a subtree
CHECK(notre::debug::dump_ast<"\\B">() == "not a word boundary \\B\n"sv);

// quotes are escaped against the ACTIVE delimiter only: " inside a
// double-quoted string<>, ' inside a single-quoted character<>
CHECK(notre::debug::dump_ast<"a\"b'c">() == "string \"a\\\"b'c\"\n"sv);
CHECK(notre::debug::dump_ast<"[\"']">().find("character '\"'") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<"[\"']">().find("character '\\''") !=
      std::string_view::npos);

// an invalid pattern dumps the diagnostic instead of a tree
CHECK(notre::debug::dump_ast<"a(b|c">().find("regex syntax error") !=
      std::string_view::npos);

// no pattern in this suite falls through to the generic <atom> label
CHECK(notre::debug::dump_ast<"^(?<n>a|b)+\\d\\1$">().find("<atom>") ==
      std::string_view::npos);

#else

// ---------------------------------------------------------------------------
// C++17: patterns are constexpr fixed_string variables with linkage
// ---------------------------------------------------------------------------
static constexpr auto good = ctll::fixed_string{"[a-z]+"};
static constexpr auto bad = ctll::fixed_string{"a(b|c"};

CHECK(notre::valid<good>);
CHECK(!notre::valid<bad>);
CHECK(notre::error_info<good>().ok());

constexpr auto e = notre::error_info<bad>();
CHECK(e.kind == notre::error_kind::syntax);
CHECK(e.position == 5 && e.line == 1 && e.column == 6);
CHECK(notre::error_message<good>() == std::string_view{});
CHECK(notre::error_message<bad>() ==
      std::string_view{
          "notre: regex syntax error at position 5 (line 1, column 6)\n"
          "  a(b|c\n"
          "       ^ a ) is missing"});

static constexpr auto grp = ctll::fixed_string{"a(b|c)+"};
CHECK(notre::debug::dump_ast<grp>().find("alternation") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<grp>().find("<atom>") == std::string_view::npos);

#endif

// ---------------------------------------------------------------------------
// For every version of C++. What a function writes while compiling, it has to
// write while running, too.
// ---------------------------------------------------------------------------

template <void (*Write)(notre::detail::writer &)>
std::string write_while_running() {
  notre::detail::writer counter;
  Write(counter);
  std::string text(counter.size, '?');
  notre::detail::writer out{&text[0]};
  Write(out);
  return text;
}

/// As ==, which MSVC 14.29 works out wrongly for bytes from 0x80 on.
constexpr bool is_same_text(std::string_view one, std::string_view other) {
  while (!one.empty() && !other.empty() && one[0] == other[0]) {
    one.remove_prefix(1);
    other.remove_prefix(1);
  }
  return one.empty() && other.empty();
}

#define CHECK_TEXT(gives, write, ...)                                          \
  static_assert(is_same_text(gives, __VA_ARGS__));                             \
  TEST(Diagnostics, CHECK_NAME(__LINE__)) {                                    \
    const std::string_view text{__VA_ARGS__};                                  \
    EXPECT_EQ(gives, text);                                                    \
    EXPECT_EQ(write_while_running<write>(), text);                             \
  }
#define CHECK_MESSAGE(pattern, ...)                                            \
  CHECK_TEXT(notre::error_message<pattern>(),                                  \
             notre::detail::write_problem_of<pattern>, __VA_ARGS__)
#define CHECK_TREE(pattern, ...)                                               \
  CHECK_TEXT(notre::debug::dump_ast<pattern>(),                                \
             notre::detail::write_tree_of<pattern>, __VA_ARGS__)

// a mistake that is only in the meaning has a place and a reason, too
static constexpr ctll::fixed_string no_property = "a\\p{L}\\P{Klingon}b\\p{x}";
CHECK(!notre::valid<no_property>);
CHECK_MESSAGE(no_property,
              "notre: regex syntax error at position 6 (line 1, column 7)\n"
              "  a\\p{L}\\P{Klingon}b\\p{x}\n"
              "        ^ there is no such property")
static constexpr ctll::fixed_string no_group = "[^\\p{x}](?2)";
CHECK(notre::error_info<no_group>().position == 8);
CHECK(notre::error_info<no_group>().reason ==
      std::string_view{"there is no such group"});
static constexpr ctll::fixed_string in_set = "[^a\\p{x}]";
CHECK(notre::error_info<in_set>().position == 3);

// only the line of the mistake is there, and control characters are spaces
static constexpr ctll::fixed_string in_lines = "ab\ncd\te\x1B)f\ngh";
CHECK_MESSAGE(in_lines,
              "notre: regex syntax error at position 8 (line 2, column 6)\n"
              "  cd e )f\n"
              "       ^ this ) has no (")

// of a long line, only what is near the mistake
#define TEN "0123456789"
#define FIFTY TEN TEN TEN TEN TEN
static constexpr ctll::fixed_string long_line = "abcd" FIFTY TEN ")" FIFTY;
CHECK_MESSAGE(long_line,
              "notre: regex syntax error at position 64 (line 1, column 65)\n"
              "  " FIFTY TEN ")" TEN "0\n"
              "  "
              "                                                            "
              "^ this ) has no (")

// a character has one place in the line, however it was written
static constexpr ctll::fixed_string in_bytes = "\xC3\xA9\xE2\x82\xAC)";
CHECK_MESSAGE(in_bytes,
              "notre: regex syntax error at position 5 (line 1, column 6)\n"
              "  \xC3\xA9\xE2\x82\xAC)\n"
              "    ^ this ) has no (")
static constexpr ctll::fixed_string in_characters = U"\u00E9\u20AC)";
CHECK_MESSAGE(in_characters,
              "notre: regex syntax error at position 2 (line 1, column 3)\n"
              "  \xC3\xA9\xE2\x82\xAC)\n"
              "    ^ this ) has no (")
static constexpr ctll::fixed_string in_latin = "\xE9\xE9)";
CHECK_MESSAGE(in_latin,
              "notre: regex syntax error at position 2 (line 1, column 3)\n"
              "  \xC3\xA9\xC3\xA9)\n"
              "    ^ this ) has no (")

static constexpr ctll::fixed_string like_bytes = U"01234567\u00C3\u0180)";
CHECK_MESSAGE(like_bytes,
              "notre: regex syntax error at position 10 (line 1, column 11)\n"
              "  01234567\xC3\x83\xC6\x80)\n"
              "            ^ this ) has no (")

// the tree of a pattern, with every kind of part
static constexpr ctll::fixed_string nothing = "";
CHECK_TREE(nothing, "empty\n")
static constexpr ctll::fixed_string sets =
    "^(?<y>[^-a-c\\d[:^alpha:]\\P{L}\\n]{2,}?)$";
CHECK_TREE(sets, "sequence\n"
                 "  anchor ^ (begin, or of a line in multiline mode)\n"
                 "  capture #1 <y>\n"
                 "    {2,} (at least 2) lazy\n"
                 "      negated set [^...]\n"
                 "        character '-'\n"
                 "        range 'a'-'c'\n"
                 "        \\d (a digit)\n"
                 "        [:^alpha:]\n"
                 "        \\P{L}\n"
                 "        character '\\n'\n"
                 "  anchor $ (end, or of a line in multiline mode)\n")
static constexpr ctll::fixed_string branches = "(?:ab|c.|)++(?i)\\W\\N\\p{Lu}";
CHECK_TREE(branches, "sequence\n"
                     "  + (one or more) possessive\n"
                     "    alternation\n"
                     "      string \"ab\"\n"
                     "      sequence\n"
                     "        character 'c'\n"
                     "        . (any character)\n"
                     "      empty\n"
                     "  mode switch (?i)\n"
                     "  \\W (not a word character)\n"
                     "  \\N (not a line end)\n"
                     "  \\p{Lu}\n")
static constexpr ctll::fixed_string references =
    "(a)(?(1)b|cd*)(?(?=x)y)(?(<n>)z)(?<n>\\1\\k<n>(?1)(?&n))";
CHECK_TREE(references, "sequence\n"
                       "  capture #1\n"
                       "    character 'a'\n"
                       "  conditional on capture #1\n"
                       "    if-matched:\n"
                       "      character 'b'\n"
                       "    else:\n"
                       "      character 'c'\n"
                       "      * (zero or more) greedy\n"
                       "        character 'd'\n"
                       "  conditional on a look\n"
                       "    lookahead (?=...)\n"
                       "      character 'x'\n"
                       "    if-matched:\n"
                       "      character 'y'\n"
                       "  conditional on capture <n>\n"
                       "    if-matched:\n"
                       "      character 'z'\n"
                       "  capture #2 <n>\n"
                       "    back-reference \\1\n"
                       "    back-reference \\k<n>\n"
                       "    subroutine (?1)\n"
                       "    subroutine (?&n)\n")
static constexpr ctll::fixed_string recursion = "a(?R)?(?(R)b|c)(?(R1)d)(e)";
CHECK_TREE(recursion, "sequence\n"
                      "  character 'a'\n"
                      "  ? (optional) greedy\n"
                      "    subroutine (?0)\n"
                      "  conditional on a call\n"
                      "    if-matched:\n"
                      "      character 'b'\n"
                      "    else:\n"
                      "      character 'c'\n"
                      "  conditional on a call of #1\n"
                      "    if-matched:\n"
                      "      character 'd'\n"
                      "  capture #1\n"
                      "    character 'e'\n")
static constexpr ctll::fixed_string anchors =
    "\\A(?>a?|b{3})(?!c{1,2})(?<!d|ef)(?<=g)\\b\\B\\K(?C7)(?C'here')\\Z\\z"
    "\\G(?(DEFINE)(h))";
CHECK_TREE(anchors, "sequence\n"
                    "  anchor \\A (subject begin)\n"
                    "  atomic group (?>...)\n"
                    "    alternation\n"
                    "      ? (optional) greedy\n"
                    "        character 'a'\n"
                    "      {3} (exactly 3) greedy\n"
                    "        character 'b'\n"
                    "  negative lookahead (?!...)\n"
                    "    {1,2} greedy\n"
                    "      character 'c'\n"
                    "  negative lookbehind (?<!...)\n"
                    "    alternation\n"
                    "      character 'd'\n"
                    "      string \"ef\"\n"
                    "  lookbehind (?<=...)\n"
                    "    character 'g'\n"
                    "  word boundary \\b\n"
                    "  not a word boundary \\B\n"
                    "  match reset \\K\n"
                    "  callout (?C7)\n"
                    "  callout (?C'here')\n"
                    "  anchor \\Z (subject end, before a final newline)\n"
                    "  anchor \\z (subject end)\n"
                    "  anchor \\G (search begin)\n"
                    "  define (?(DEFINE)...)\n"
                    "    capture #1\n"
                    "      character 'h'\n")
static constexpr ctll::fixed_string characters = U"\\t\\\\\"'\u00E9\u20AC[']";
CHECK_TREE(characters, "sequence\n"
                       "  string \"\\t\\\\\\\"'\\x{e9}\\x{20ac}\"\n"
                       "  set [...]\n"
                       "    character '\\''\n")
CHECK_TREE(no_property, notre::error_message<no_property>())
