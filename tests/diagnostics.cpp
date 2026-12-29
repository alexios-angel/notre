// Diagnostics and constexpr-debugging tests. Compilation IS the test:
// every claim is a static_assert, so a clean build is a passing suite.
#include "check.hpp"
#include <notre.hpp>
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
      "       ^"sv);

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
CHECK(notre::debug::dump_ast<"^ab$">().find("anchor ^ (line begin)") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<"^ab$">().find("anchor $ (line end)") !=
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
          "       ^"});

static constexpr auto grp = ctll::fixed_string{"a(b|c)+"};
CHECK(notre::debug::dump_ast<grp>().find("alternation") !=
      std::string_view::npos);
CHECK(notre::debug::dump_ast<grp>().find("<atom>") == std::string_view::npos);

#endif
