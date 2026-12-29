#include "check.hpp"
#include <notre.hpp>

using namespace notre::test_literals;

#if !NOTRE_CNTTP_COMPILER_CHECK
#define NOTRE_TEST(pattern) (pattern##_notre_test)
#else

template <ctll::fixed_string input> constexpr bool test() {
  if (notre::is_constant_evaluated()) {
    constexpr auto _input = input;
    return ctll::parser<notre::pcre, _input>::template correct_with<>;
  }
  // When the test runs, the pattern is read once more.
  constexpr int size = static_cast<int>(input.size());
  return notre::detail::read<size>(input.begin()).grammatical;
}

#define NOTRE_TEST(pattern) test<pattern>()
#endif

// basics
CHECK(NOTRE_TEST(""));
CHECK(NOTRE_TEST("."));
CHECK(NOTRE_TEST("a"));
CHECK(NOTRE_TEST("ab"));
CHECK(NOTRE_TEST("a|b"));
CHECK(NOTRE_TEST("a|"));
CHECK(NOTRE_TEST("|b"));
CHECK(NOTRE_TEST("|"));
CHECK(NOTRE_TEST("n"));

// repetation
CHECK(NOTRE_TEST("x?"));  // optional
CHECK(NOTRE_TEST("x??")); // optional lazy
CHECK(NOTRE_TEST("x?+")); // optional possessive
CHECK(NOTRE_TEST("x*"));
CHECK(NOTRE_TEST("x*+"));
CHECK(NOTRE_TEST("x*?"));
CHECK(NOTRE_TEST("x+"));
CHECK(NOTRE_TEST("x++"));
CHECK(NOTRE_TEST("x+?"));
CHECK(NOTRE_TEST("x{1}"));
CHECK(NOTRE_TEST("x{1,4}"));
CHECK(NOTRE_TEST("x{1,4}+"));
CHECK(NOTRE_TEST("x{1,4}?"));
CHECK(NOTRE_TEST("x{1,}"));
CHECK(NOTRE_TEST("x{1,}+"));
CHECK(NOTRE_TEST("x{1,}?"));

// character sets
CHECK(NOTRE_TEST("[abc]"));    // [abc]
CHECK(NOTRE_TEST("[a-c]"));    // [abc]
CHECK(NOTRE_TEST("[a-ce-g]")); // [abcefg]
CHECK(NOTRE_TEST("[xa-c]"));   // [xabc]
CHECK(NOTRE_TEST("[a-cy]"));   // [abcy]
CHECK(NOTRE_TEST("\\d"));      // digit
CHECK(NOTRE_TEST("\\D"));      // non-digit
CHECK(NOTRE_TEST("\\s"));      // whitespace
CHECK(NOTRE_TEST("\\S"));      // non-whitespace
CHECK(NOTRE_TEST("\\w"));      // word character
CHECK(NOTRE_TEST("\\W"));      // non-word character

// assertions
CHECK(NOTRE_TEST("^"));
CHECK(NOTRE_TEST("$"));

// special characters
CHECK(NOTRE_TEST("\\n")); // new line
CHECK(NOTRE_TEST("\\r")); // return carriage
CHECK(NOTRE_TEST("\\t")); // tab
CHECK(NOTRE_TEST("\\0")); // NULL
CHECK(NOTRE_TEST("\\xAB"));
CHECK(NOTRE_TEST("\\x{A}"));
CHECK(NOTRE_TEST("\\x{10ABCD}"));
CHECK(not NOTRE_TEST("\\x{ABCDEF}"));
CHECK(not NOTRE_TEST("\\x{ABCDEFG}"));

// named sets
CHECK(NOTRE_TEST("[[:alpha:][:digit:]]"));
CHECK(NOTRE_TEST("[^[:alpha:][:digit:]]"));
CHECK(NOTRE_TEST("[[:^alpha:][:^digit:]]"));
CHECK(NOTRE_TEST("[[:alpha:][:digit:]]+"));

// captures
CHECK(NOTRE_TEST("<not capture>"));
CHECK(NOTRE_TEST("(nonname)"));
CHECK(NOTRE_TEST("(non<name>)"));
CHECK(NOTRE_TEST("(?:noncapture)"));
CHECK(NOTRE_TEST("(?:non<cap>ture)"));
CHECK(NOTRE_TEST("(?<hello>:named)"));

// LIBC++ tests
CHECK(NOTRE_TEST(""));
CHECK(NOTRE_TEST("(.*).*"));
CHECK(NOTRE_TEST("(?=^)b")); // positive lookahead
CHECK(NOTRE_TEST("(a*)*"));
CHECK(NOTRE_TEST("(ab)*c"));
CHECK(NOTRE_TEST("(tour|to|t)+"));
CHECK(NOTRE_TEST("(tour|to|tournament)+"));
CHECK(NOTRE_TEST("(tour|to|tournament)+\ntourna"));
CHECK(NOTRE_TEST("-.*,.*-"));

CHECK(NOTRE_TEST("-\\(.*\\),\\1-"));
CHECK(NOTRE_TEST("A[[:lower:]]B"));
CHECK(NOTRE_TEST("A[^[:lower:]0-9]B"));
CHECK(NOTRE_TEST("A[^[:lower:]]B"));
// static_assert(NOTRE_TEST("Jeff(?!s\\b)")); // negative lookahead
// static_assert(NOTRE_TEST("Jeff(?=s\\b)")); // positive lookahead
CHECK(NOTRE_TEST("[\\n]+"));
CHECK(NOTRE_TEST("[^\\0]*"));
CHECK(NOTRE_TEST("[^\\W]"));
// static_assert(NOTRE_TEST("[a[.ch.]z]"));
// static_assert(NOTRE_TEST("[a[.hyphen.]z]"));
// static_assert(NOTRE_TEST("[a[=M=]z]"));
CHECK(NOTRE_TEST("[abfor]*"));
CHECK(NOTRE_TEST("[ace1-9]*"));
CHECK(NOTRE_TEST("[ace1-9]+"));
CHECK(NOTRE_TEST("[ace1-9]\\{1,\\}"));
CHECK(NOTRE_TEST("[ace1-9]{1,}"));
CHECK(NOTRE_TEST("\\(.*\\).*"));
CHECK(NOTRE_TEST("\\(a*\\)*"));
CHECK(NOTRE_TEST("\\(ab\\)*c"));
CHECK(NOTRE_TEST("\\d[\\W]k"));
CHECK(NOTRE_TEST("^[a-f]$"));
CHECK(NOTRE_TEST("^[a]$"));
CHECK(NOTRE_TEST("^[ab]$"));
CHECK(NOTRE_TEST("/"));
CHECK(NOTRE_TEST("[/]"));
CHECK(NOTRE_TEST("[\\[]"));
CHECK(NOTRE_TEST("[\\[-a]"));
CHECK(NOTRE_TEST("[\\[-\\[]"));
CHECK(NOTRE_TEST("[/-/]"));
CHECK(NOTRE_TEST("[!-/]"));
CHECK(NOTRE_TEST("[|]"));
CHECK(NOTRE_TEST("^abc"));
CHECK(NOTRE_TEST("a"));
CHECK(NOTRE_TEST("a(?=^)b")); // positive lookahead
CHECK(NOTRE_TEST("a*"));
CHECK(NOTRE_TEST("a*?"));
CHECK(NOTRE_TEST("a.\\{3,5\\}c"));
CHECK(NOTRE_TEST("a.c"));
CHECK(NOTRE_TEST("a.{3,5}c"));
CHECK(NOTRE_TEST("a\\{100000000000000000\\}"));
CHECK(NOTRE_TEST("ab"));
CHECK(NOTRE_TEST("ab*c"));
CHECK(NOTRE_TEST("ab\\{3,5\\}c"));
CHECK(NOTRE_TEST("abc$"));
CHECK(NOTRE_TEST("ab{3,5}c"));
CHECK(NOTRE_TEST("a{100000000000000000}"));
CHECK(NOTRE_TEST("b*"));
CHECK(NOTRE_TEST("ba"));
CHECK(NOTRE_TEST("bc"));
CHECK(NOTRE_TEST("cd((e)fg)hi"));
CHECK(NOTRE_TEST("cd((e)fg)hi|(z)"));
CHECK(NOTRE_TEST("cd\\(\\(e\\)fg\\)hi"));
CHECK(NOTRE_TEST("cdefghi"));
CHECK(NOTRE_TEST("q[^u]"));
CHECK(NOTRE_TEST("tour\n\ntournament"));
CHECK(NOTRE_TEST("tour\nto\ntournament"));
CHECK(NOTRE_TEST("tour|to|tournament"));
CHECK(NOTRE_TEST("z"));
CHECK(NOTRE_TEST("=!"));
CHECK(NOTRE_TEST("[=!]"));
CHECK(NOTRE_TEST("(=!)"));
CHECK(NOTRE_TEST("(?!test)"));
CHECK(NOTRE_TEST("(?=test)"));
CHECK(NOTRE_TEST("^(?=.*(.)\\g{1}+.*)[a-z]+"));
CHECK(NOTRE_TEST("^(?=.*(a)\\g{1}.*)$"));

CHECK(NOTRE_TEST("\\b"));
CHECK(NOTRE_TEST("\\A"));
CHECK(!NOTRE_TEST("[\\A]"));
CHECK(!NOTRE_TEST("\\i")); // this is not existing backslash
CHECK(NOTRE_TEST("(.*)\\1"));

// comments
CHECK(NOTRE_TEST("(?#comment)"));
CHECK(NOTRE_TEST("(?#)"));
CHECK(NOTRE_TEST("a(?#comment)b"));
CHECK(NOTRE_TEST("(?#anything but a close paren: [{(^$.*+?|\\)"));
CHECK(!NOTRE_TEST("(?#unterminated"));
CHECK(!NOTRE_TEST(
    "(?#x))")); // ends at the first close paren; stray paren is an error

// named capture syntaxes (issue #325)
CHECK(NOTRE_TEST("(?<name>a)"));
CHECK(NOTRE_TEST("(?P<name>a)"));
CHECK(NOTRE_TEST("(?'name'a)"));
CHECK(!NOTRE_TEST("(?P[a])"));     // P requires <name> or >name
CHECK(!NOTRE_TEST("(?P'name'a)")); // P only takes the angle form
CHECK(!NOTRE_TEST("(?'name)"));    // unterminated name quote
CHECK(!NOTRE_TEST("(?''a)"));      // empty name
CHECK(!NOTRE_TEST("(?P<name'a)")); // mismatched delimiters

// subroutine call syntaxes
CHECK(NOTRE_TEST("(?1)"));
CHECK(NOTRE_TEST("(?12)"));
CHECK(NOTRE_TEST("(?-1)"));
CHECK(NOTRE_TEST("(?+1)"));
CHECK(NOTRE_TEST("(?&name)"));
CHECK(NOTRE_TEST("(?P>name)"));
CHECK(NOTRE_TEST("\\g<name>"));
CHECK(NOTRE_TEST("\\g'name'"));
CHECK(NOTRE_TEST("\\g<1>"));
CHECK(NOTRE_TEST("\\g'1'"));
CHECK(NOTRE_TEST("(?R)"));
CHECK(!NOTRE_TEST("(?&)"));     // missing name
CHECK(!NOTRE_TEST("\\g<name")); // unterminated
CHECK(!NOTRE_TEST("\\g<>"));    // empty
CHECK(!NOTRE_TEST("(?P>name")); // unterminated

// action-level rejects (need the semantic actions, not just the grammar)
#if !NOTRE_CNTTP_COMPILER_CHECK
#define NOTRE_SYNTAX(pattern) (pattern##_notre_syntax)
#else
template <ctll::fixed_string input> constexpr bool syntax_test() {
  constexpr auto _input = input;
  return ctll::parser<notre::pcre, _input, notre::pcre_actions>::
      template correct_with<notre::pcre_context<>>;
}
#define NOTRE_SYNTAX(pattern) syntax_test<pattern>()
#endif

CHECK(NOTRE_SYNTAX("(?0)"));      // recursion of the whole pattern
CHECK(!NOTRE_SYNTAX("(?-1)"));    // no group defined before the call
CHECK(!NOTRE_SYNTAX("(a)(?-2)")); // reaches before the first group
CHECK(NOTRE_SYNTAX("(a)(?-1)"));
CHECK(NOTRE_SYNTAX("(a)(?+1)(b)"));

// match point reset
CHECK(NOTRE_TEST("a\\Kb"));
CHECK(NOTRE_TEST("\\K"));
CHECK(!NOTRE_TEST("[\\K]")); // not an escape inside a class

// conditional patterns
CHECK(NOTRE_TEST("(?(1)a|b)"));
CHECK(NOTRE_TEST("(?(1)a)"));
CHECK(NOTRE_TEST("(?(1)|b)"));
CHECK(NOTRE_TEST("(?(-1)a|b)"));
CHECK(NOTRE_TEST("(?(+1)a|b)"));
CHECK(NOTRE_TEST("(?(<name>)a|b)"));
CHECK(NOTRE_TEST("(?('name')a|b)"));
CHECK(NOTRE_TEST("(?(name)a|b)"));
CHECK(NOTRE_TEST("(?(?=x)a|b)"));
CHECK(NOTRE_TEST("(?(?!x)a|b)"));
CHECK(NOTRE_TEST("(?(?<=x)a|b)"));
CHECK(NOTRE_TEST("(?(?<!x)a|b)"));
CHECK(NOTRE_TEST("(?(DEFINE)(?<d>x))"));
CHECK(!NOTRE_TEST("(?()a)"));      // empty condition
CHECK(!NOTRE_TEST("(?(1)a|b|c)")); // more than two branches
CHECK(!NOTRE_TEST("(?(1)a|b"));    // unterminated

// conditional action-level rejects
CHECK(!NOTRE_SYNTAX("(?(0)a)"));        // no group zero
CHECK(!NOTRE_SYNTAX("(?(2)a)"));        // group must already exist
CHECK(!NOTRE_SYNTAX("(?(-1)a)"));       // nothing behind
CHECK(!NOTRE_SYNTAX("(?(R1)a|b)"));     // no such group
CHECK(!NOTRE_SYNTAX("(?(DEFINE)a|b)")); // DEFINE cannot have an alternative
CHECK(NOTRE_SYNTAX("(?(R)a|b)"));
CHECK(NOTRE_SYNTAX("(a)(?(1)b|c)"));
CHECK(NOTRE_SYNTAX("(a)(?(+1)x)(b)"));

// octal escapes
CHECK(NOTRE_TEST("\\o{101}"));
CHECK(NOTRE_TEST("\\0"));
CHECK(NOTRE_TEST("\\07"));
CHECK(NOTRE_TEST("\\077"));
CHECK(NOTRE_TEST("[\\o{40}-\\o{176}]"));
CHECK(!NOTRE_TEST("\\o{}"));   // empty
CHECK(!NOTRE_TEST("\\o{18}")); // 8 is not an octal digit
CHECK(!NOTRE_TEST("\\o101"));  // braces are required

// control characters
CHECK(NOTRE_TEST("\\cA"));
CHECK(NOTRE_TEST("\\cz"));
CHECK(NOTRE_TEST("\\c["));
CHECK(NOTRE_TEST("\\c\\"));
CHECK(NOTRE_TEST("\\c?"));
CHECK(NOTRE_TEST("[\\cA-\\cZ]"));
CHECK(!NOTRE_TEST("\\c")); // needs a following character
CHECK(NOTRE_TEST("\\c5")); // any printable character will do, as in PCRE2
CHECK(!NOTRE_TEST("\\c\u00e9"));

// grapheme cluster
CHECK(NOTRE_TEST("\\X"));
CHECK(NOTRE_TEST("\\X+"));
CHECK(!NOTRE_TEST("[\\X]")); // not valid inside a class

// callouts
CHECK(NOTRE_TEST("(?C)"));
CHECK(NOTRE_TEST("(?C0)"));
CHECK(NOTRE_TEST("(?C255)"));
CHECK(NOTRE_TEST("(?C'name')"));
CHECK(NOTRE_TEST("(?C\"name\")"));
CHECK(NOTRE_TEST("(?C'a b c!')")); // any characters except the delimiter
CHECK(!NOTRE_TEST("(?C'')"));      // empty name
CHECK(!NOTRE_TEST("(?Cx)"));       // neither number nor delimited name
CHECK(!NOTRE_TEST("(?C'unterminated"));
CHECK(!NOTRE_TEST("(?C7"));
CHECK(!NOTRE_TEST("(?C'mixed\")")); // mismatched delimiters
