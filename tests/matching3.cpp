#include "check.hpp"
#include <notre-unicode.hpp>
#include <string_view>

using namespace notre::literals;
using namespace notre::test_literals;
using namespace std::string_view_literals;

#if NOTRE_CNTTP_COMPILER_CHECK

#define TEST_MATCH(id, pattern, subject) CHECK(notre::match<pattern>(subject))

#define TEST_SEARCH(id, pattern, subject) CHECK(notre::search<pattern>(subject))

#define TEST_NOT_MATCH(id, pattern, subject)                                   \
  CHECK(!notre::match<pattern>(subject))

#define TEST_NOT_SEARCH(id, pattern, subject)                                  \
  CHECK(!notre::search<pattern>(subject))

#else

#define TEST_MATCH(id, pattern, subject)                                       \
  static constexpr inline auto _ptn##id = ctll::fixed_string(pattern);         \
  CHECK(notre::re<_ptn##id>().match(subject))

#define TEST_SEARCH(id, pattern, subject)                                      \
  static constexpr inline auto _ptn##id = ctll::fixed_string(pattern);         \
  CHECK(notre::re<_ptn##id>().search(subject))

#define TEST_NOT_MATCH(id, pattern, subject)                                   \
  static constexpr inline auto _ptn##id = ctll::fixed_string(pattern);         \
  CHECK(!notre::re<_ptn##id>().match(subject))

#define TEST_NOT_SEARCH(id, pattern, subject)                                  \
  static constexpr inline auto _ptn##id = ctll::fixed_string(pattern);         \
  CHECK(!notre::re<_ptn##id>().search(subject))
#endif

TEST_MATCH(1, "blabla", "blabla");
TEST_NOT_MATCH(2, "blabla", "blabla2");

TEST_SEARCH(3, "", "abc");
TEST_MATCH(4, "abc", "abc");

TEST_MATCH(5, "a", "a");
TEST_SEARCH(6, "a", "abc");
TEST_SEARCH(7, "b", "abc");
TEST_NOT_MATCH(8, "^b", "abc");
TEST_NOT_MATCH(9, "b", "a");
TEST_MATCH(10, ".", "a");
TEST_SEARCH(11, ".", "abc");
TEST_MATCH(12, "[\\-]", "-");
TEST_MATCH(13, "[\\\\]", "\\");
TEST_MATCH(14, "[a-z]", "a");
TEST_MATCH(15, "[a-z]", "f");
TEST_MATCH(16, "[a-z]", "z");
TEST_NOT_MATCH(17, "[a-z]", "Z");
TEST_MATCH(18, "^[\\x30-\\x39]+?$", "123456789");
TEST_MATCH(19, "[a-z0-9]", "0");
TEST_NOT_MATCH(20, "[a-z0-9]", "A");
TEST_MATCH(21, "[[:xdigit:]]", "0");
TEST_MATCH(22, "[[:xdigit:]]", "9");
TEST_MATCH(22b, "[[:xdigit:]]", "a");
TEST_MATCH(23, "[[:xdigit:]]", "A");
TEST_MATCH(24, "[[:xdigit:]]", "f");
TEST_NOT_MATCH(25, "[[:xdigit:]]", "g");
TEST_MATCH(26, "abcdef", "abcdef");
TEST_NOT_MATCH(27, "abcdef", "abcGef");
TEST_MATCH(28, "", "");
TEST_MATCH(29, "(?:a|b|c)", "a");
TEST_MATCH(30, "(?:a|b|c)", "b");
TEST_MATCH(31, "(?:a|b|c)", "c");
TEST_NOT_MATCH(32, "(?:a|b|c)", "d");
TEST_MATCH(33, "(?:xy)?", "xy");
TEST_MATCH(34, "(?:xy)?", "");
TEST_SEARCH(35, "(?:xy)?", "zxy");
TEST_SEARCH(36, "(?:xy)?$", "zxy");
TEST_NOT_MATCH(37, "~(?:xy)?$", "zxy");

TEST_MATCH(38, "^abc", "abc");
TEST_MATCH(39, "^def$", "def");
TEST_NOT_MATCH(40, "a^", "a");
TEST_NOT_MATCH(41, "$a", "a");

TEST_SEARCH(42, "a+?", "aaax");
TEST_SEARCH(43, "a+?", "ax");
TEST_NOT_MATCH(44, "a+?", "x");

TEST_SEARCH(45, "a++", "aaax");
TEST_SEARCH(46, "a++", "ax");
TEST_NOT_MATCH(47, "a++", "x");

TEST_MATCH(48, "a*?x", "aaax");
TEST_MATCH(49, "a*?x", "ax");
TEST_MATCH(50, "a*?x", "x");
TEST_NOT_MATCH(51, "a*?x", "y");

TEST_MATCH(52, "a*+x", "aaax");
TEST_MATCH(53, "a*+x", "ax");
TEST_MATCH(54, "a*+x", "x");
TEST_NOT_MATCH(55, "a*+x", "y");

TEST_NOT_MATCH(56, "a*+ab", "aaab");
TEST_NOT_MATCH(57, "a++ab", "aaab");
TEST_NOT_MATCH(58, "a*+ab", "ab");
TEST_NOT_MATCH(59, "a++ab", "aab");

TEST_MATCH(60, "a*+ba", "aaba");
TEST_MATCH(61, "a++ba", "aaba");
TEST_MATCH(62, "a*+ba", "ba");
TEST_MATCH(63, "a++ba", "aba");

TEST_MATCH(64, "a{3,}x", "aaax");
TEST_MATCH(65, "a{3,}x", "aaaax");

TEST_MATCH(66, "^a{5}", "aaaaa");
TEST_SEARCH(67, "^a{5}", "aaaaaa");
TEST_NOT_MATCH(68, "^a{5}$", "aaaaaa");

TEST_MATCH(69, "a*", "aaa");
TEST_MATCH(70, "a+", "aaa");
TEST_MATCH(71, "a*", "");
TEST_MATCH(72, "a+", "a");

TEST_MATCH(73, "a*$", "aaa");
TEST_MATCH(74, "a+$", "aaa");
TEST_MATCH(75, "a*$", "");
TEST_MATCH(76, "a+$", "a");

TEST_MATCH(77, "a*xb", "aaxb");
TEST_MATCH(78, "a+xb", "aaxb");
TEST_MATCH(79, "a*xb", "xb");
TEST_MATCH(80, "a+xb", "axb");

TEST_MATCH(81, "a*ab", "aaab");
TEST_MATCH(82, "a+ab", "aaab");
TEST_MATCH(83, "a*ab", "ab");
TEST_MATCH(84, "a+ab", "aab");

TEST_NOT_MATCH(85, "^a{2,5}ab", "aab");
TEST_MATCH(86, "^a{2,5}ab", "aaab");
TEST_MATCH(87, "^a{2,5}ab", "aaaab");
TEST_MATCH(88, "^a{2,5}ab", "aaaaab");
TEST_MATCH(89, "^a{2,5}ab", "aaaaaab");
TEST_NOT_MATCH(90, "^a{2,5}ab", "aaaaaaab");

TEST_MATCH(91, "(abc)", "abc");
TEST_MATCH(92, "(abc)+", "abc");
TEST_MATCH(93, "(abc)+", "abcabc");
TEST_MATCH(94, "(abc)+", "abcabcabc");

TEST_MATCH(95, "(?<name>abc)", "abc");
TEST_MATCH(96, "(?<name>abc)+", "abc");
TEST_MATCH(97, "(?<name>abc)+", "abcabc");
TEST_MATCH(98, "(?<name>abc)+", "abcabcabc");
TEST_NOT_MATCH(99, "(?<name>abc)+", "name");

TEST_MATCH(101, "^([0-9]+[a-z]+)+", "123abc456def");

TEST_MATCH(102, "^([0-9]++[a-z]++)+", "123abc456def");

TEST_SEARCH(103, "^([0-9]+?[a-z]+?)+", "123abc456def");

TEST_MATCH(104, "^([0-9]+?[a-z]++)+", "123abc456def");

TEST_MATCH(105, "^([a-z]+):\\g{1}$", "abc:abc"sv);

TEST_NOT_MATCH(106, "^([a-z]+):\\g{1}$", "abc:abce"sv);
TEST_MATCH(107, "^([a-z]+)\\g{1}$", "abcabc"sv);
TEST_NOT_MATCH(108, "^([a-z]+)\\g{1}$", "abcabcd"sv);

TEST_MATCH(109, "^([a-z]+)\\g{-1}$", "abcabc"sv);

TEST_MATCH(110, "^(?<text>[a-z]+):\\g{text}$", "abc:abc"sv);

TEST_MATCH(111, "^abc$", "abc");

TEST_MATCH(112, "\\[\\]", "[]");

TEST_MATCH(113, "a+(?!b)", "aaaaaa");
TEST_MATCH(114, "a+(?!b).", "aaaaaac");
TEST_MATCH(115, "a+(?=b).", "aaaaaab");

TEST_NOT_MATCH(116, "a++a", "aaa"sv);
TEST_MATCH(117, "a++a*+", "aaa"sv);

TEST_MATCH(118, "^(\\w+)", "WORD");

TEST_MATCH(203, "(?=foo)foo", "foo");
TEST_MATCH(204, "(?!notfoo)foo", "foo");

TEST_MATCH(205, "ab(?<=ab)foo", "abfoo");
TEST_MATCH(206, "ab(?<!foo)foo", "abfoo");

// modes
TEST_MATCH(207, "(?i)AB(?c)AB", "abAB");

// bug

TEST_MATCH(210, "x+?", "x");
TEST_MATCH(211, "x+", "x");
TEST_MATCH(212, "x+?", L"x");
TEST_MATCH(213, "x+", L"x");
TEST_MATCH(214, "x+?", u8"x");
TEST_MATCH(215, "x+", u8"x");
TEST_SEARCH(216, "(?<!a)b", "xb");
TEST_SEARCH(217, "(?<!a)b", L"xb");
TEST_SEARCH(218, "(?<!a)b", u8"xb");
// TODO need to check this out...
// TEST_NOT_SEARCH(219, u8"(?<!č)b", u8"čb");
// TEST_SEARCH(220, u8"(?<=č)b", u8"čb");
TEST_SEARCH(221, u8"(?<!ě)b", u8"čb");
TEST_NOT_SEARCH(222, u8"(?<=ě)b", u8"čb");

// atomic groups (yet unsupported)
TEST_MATCH(223, "(?>abc)?", "abc");
TEST_MATCH(224, "(?>abc)?", "");

TEST_MATCH(225, R"( ?[\p{N}])", " 1");
TEST_MATCH(226, R"( ?\p{N})", " 1");
TEST_MATCH(227, R"( ?\p{N}+)", " 1234");

// issue #339 (rotate didn't rotate inside of selection)
TEST_SEARCH(228, "(?<=ba|cd)s", "bas");
TEST_NOT_SEARCH(229, "(?<!ba|cd)s",
                "bas"); // negative means both "ba|cd most not be there"
TEST_SEARCH(230, "(?<=ba|cd)s", "cds");
TEST_NOT_SEARCH(231, "(?<!ba|cd)s",
                "cds"); // negative means both "ba|cd most not be there"

// issue #341 (negative empty set is any character)
TEST_MATCH(232, "[^]", "a");
TEST_NOT_MATCH(233, "[^]", "");
TEST_MATCH(234, "[^]+", "x");
TEST_MATCH(235, "[^]?", "");

// issue #357 (unsigned chars vs signed chars)
TEST_MATCH(236, "«««", "«««");

// comments (?#...)
TEST_MATCH(237, "(?#comment)abc", "abc");
TEST_MATCH(238, "a(?#comment)b", "ab");
TEST_MATCH(239, "ab(?#comment)", "ab");
TEST_MATCH(240, "(?#)x", "x");
TEST_MATCH(241, "(?#a)(?#b)x", "x");
TEST_MATCH(242, "(?#only)", "");
TEST_MATCH(243, "(a(?#x)b)c", "abc");
TEST_MATCH(244, "a|(?#x)b", "b");
TEST_MATCH(245, "a(?#[]{}(^$.*+?|\\)b", "ab"); // any special except close paren
TEST_MATCH(246, "a(?#(inner)b",
           "ab"); // ends at the first close paren, no nesting
TEST_NOT_MATCH(247, "(?#x)a", "b");
TEST_MATCH(248, "#+", "###"); // literal hash still matches
TEST_MATCH(249, "[#a]+", "a#a");
TEST_MATCH(250, "(#)x", "#x");

// named captures: (?P<name>...) and (?'name'...) syntaxes (issue #325)
TEST_MATCH(251, "(?P<name>a)", "a");
TEST_MATCH(252, "(?'name'a)", "a");
TEST_MATCH(253, "(?'test1'test1)|(?<test2>test2)|(?P<test3>test3)", "test2");
TEST_MATCH(254, "(?'x'[ab])\\g{x}", "aa");
TEST_NOT_MATCH(255, "(?'x'[ab])\\g{x}", "ab");
TEST_MATCH(256, "'+", "'''"); // literal apostrophe still matches
TEST_MATCH(257, "[a']+", "a'a");
TEST_MATCH(258, "don't", "don't");
TEST_MATCH(259, "P+", "PPP"); // P is still an ordinary literal
TEST_MATCH(260, "(?<P>P)", "P");

// subroutine calls: the referenced group's pattern is matched again
TEST_MATCH(261, "(a)(?1)", "aa");
TEST_NOT_MATCH(262, "(a)(?1)", "ab");
TEST_MATCH(263, "([ab]c)(?1)", "acbc");
TEST_MATCH(264, "(?2)(x)(b)", "bxb");  // forward reference
TEST_MATCH(265, "(a)(b)(?-1)", "abb"); // relative behind
TEST_MATCH(266, "(a)(b)(?-2)", "aba");
TEST_MATCH(267, "(?+1)(q)", "qq"); // relative ahead
TEST_MATCH(268, "(?<w>ab)(?&w)", "abab");
TEST_MATCH(269, "(?P<w>ab)(?P>w)", "abab");
TEST_MATCH(270, "(?<w>ab)\\g<w>", "abab");
TEST_MATCH(271, "(?'w'ab)\\g'w'", "abab");
TEST_MATCH(272, "(ab)\\g<1>", "abab");
TEST_MATCH(273, "(ab)\\g'1'", "abab");
TEST_MATCH(274, "(a|ab)z(?1)c", "azac");
TEST_MATCH(275, "(a|ab)z(?1)c",
           "azabc"); // calls can go another way since PCRE2 10.30
TEST_MATCH(276, "(ab)(?1)+", "ababab");
TEST_MATCH(277, "(ab)c(?<=(?1)c)d", "abcd"); // call inside lookbehind
TEST_NOT_MATCH(278, "(ab)c(?<=(?1)x)d", "abcd");
TEST_MATCH(279, "(a)(?=(?1))aa", "aaa");    // call inside lookahead
TEST_MATCH(280, "((?2)b|x)(a)", "aba");     // group 1 calls group 2
TEST_MATCH(281, "(a)((?1)b)(?2)", "aabab"); // chained calls
TEST_MATCH(282, "a&b", "a&b");              // literal ampersand still matches
TEST_MATCH(283, "[&x]+", "x&x");

#if NOTRE_CNTTP_COMPILER_CHECK
// captures set inside a subroutine call revert (the call is non-capturing)
CHECK(notre::match<"([ab]c)(?1)">("acbc"sv).get<1>() == "ac"sv);
CHECK(notre::match<"((a)(b))(?1)">("abab"sv).get<2>() == "a"sv);
CHECK(notre::match<"((a)(b))(?1)">("abab"sv).get<3>() == "b"sv);
CHECK(notre::match<"((?<in>a))(?1)">("aa"sv).get<"in">() == "a"sv);
#endif

// match point reset \K: prefix is required but excluded from the match
TEST_MATCH(284, "foo\\Kbar", "foobar");
TEST_NOT_MATCH(285, "foo\\Kbar", "bar"); // the prefix is still required
TEST_SEARCH(286, "foo\\Kbar", "xxfoobarxx");
TEST_NOT_SEARCH(287, "foo\\Kbar", "xxbarxx");
TEST_MATCH(288, "\\Kabc", "abc");
TEST_MATCH(289, "(?:a\\K)+b", "aaab");
TEST_MATCH(290, "(x\\Ky)z(?1)", "xyzxy"); // \K inside a called group

#if NOTRE_CNTTP_COMPILER_CHECK
// the reported match starts at the point of the (last executed) \K
CHECK(notre::search<"foo\\Kbar">("xxfoobarxx"sv).to_view() == "bar"sv);
CHECK(notre::match<"a\\Kb\\Kc">("abc"sv).to_view() == "c"sv);
CHECK(notre::match<"(a)\\K(b)">("ab"sv).to_view() == "b"sv);
CHECK(notre::match<"(a)\\K(b)">("ab"sv).get<1>() ==
      "a"sv); // captures before \K survive
CHECK(notre::match<"(?:a\\Kb|cd)">("cd"sv).to_view() ==
      "cd"sv); // only the taken path applies
CHECK(notre::search<"[0-9]+\\K[a-z]+">("123abc"sv).to_view() == "abc"sv);
CHECK(notre::match<"abc\\K">("abc"sv).to_view().empty());
#endif

// conditional patterns (?(condition)yes|no)
TEST_MATCH(291, "(a)?(?(1)b|c)", "ab");
TEST_MATCH(292, "(a)?(?(1)b|c)", "c");
TEST_NOT_MATCH(293, "(a)?(?(1)b|c)", "b"); // group unset, no-branch required
TEST_NOT_MATCH(294, "(a)?(?(1)b|c)",
               "ac");               // backtracked (a)? leaves cond false
TEST_MATCH(295, "(a)?(?(1)b)", ""); // one branch, false condition matches empty
TEST_MATCH(296, "(a)?(?(-1)b|c)", "ab");      // relative condition
TEST_MATCH(297, "(?<w>a)?(?(<w>)b|c)", "ab"); // named, angle form
TEST_MATCH(298, "(?<w>a)?(?('w')b|c)", "c");  // named, quote form
TEST_MATCH(299, "(?<w>a)?(?(w)b|c)", "ab");   // named, bare form
TEST_MATCH(300, "(?(?=ab)a.|b.)", "ab");      // assertion condition
TEST_MATCH(301, "(?(?=ab)a.|b.)", "bx");
TEST_MATCH(302, "(?(?!ab)b.|a.)", "ab");
TEST_MATCH(303, "a(?(?<=a)b|c)", "ab"); // lookbehind condition
TEST_MATCH(304, "x(?(?<=a)b|c)", "xc");
TEST_MATCH(305, "(?(DEFINE)(?<digit>[0-9]))(?&digit)+",
           "123"); // define and call
TEST_NOT_MATCH(306, "(?(DEFINE)(?<digit>[0-9]))(?&digit)+", "12a");
TEST_MATCH(307, "(?(DEFINE)(?<d>x))y", "y"); // DEFINE body never executes
TEST_MATCH(308, "(?(DEFINE)(?<d>[0-9])(?<pair>(?&d)(?&d)))(?&pair)-(?&pair)",
           "12-34");
TEST_MATCH(309, "(a)?bx(?<=(?(1)bx|q))",
           "abx");                        // conditional inside lookbehind
TEST_MATCH(310, "(a)(?(1)b)+c", "abbbc"); // quantified conditional
TEST_MATCH(311, "(\")?(?(1)[^\"]*\"|[a-z]+)",
           "\"hi there\""); // quoted-or-bare idiom
TEST_MATCH(312, "(\")?(?(1)[^\"]*\"|[a-z]+)", "hi");
TEST_NOT_MATCH(313, "(\")?(?(1)[^\"]*\"|[a-z]+)", "\"unterminated");

#if NOTRE_CNTTP_COMPILER_CHECK
// captures inside conditional branches are real
CHECK(notre::match<"(a)?(?(1)(x)|(y))">("ax"sv).get<2>() == "x"sv);
CHECK(notre::match<"(a)?(?(1)(x)|(y))">("y"sv).get<3>() == "y"sv);
// a conditional inlined by a subroutine call still reads the original group
CHECK(notre::match<"(a)?((?(1)x|y))z(?2)">("axzx"sv));
CHECK(notre::match<"(a)?((?(1)x|y))z(?2)">("yzy"sv));
#endif

// octal escapes: \o{ddd...} and \0 with up to two more digits
TEST_MATCH(314, "\\o{101}", "A");
TEST_MATCH(315, "a\\o{7}b", "a\ab");
TEST_MATCH(316, "\\07", "\a");
TEST_MATCH(317, "\\077", "?");
TEST_MATCH(318, "\\0777", "?7"); // two digits at most, then a literal
TEST_MATCH(319, "\\011", "\t");
TEST_MATCH(320, "[\\o{101}-\\o{132}]+", "AZ"); // usable as range endpoints
TEST_MATCH(321, "[\\01-\\05]+", "\x01\x03\x05");
TEST_NOT_MATCH(322, "[\\01-\\05]", "\x06");

// control characters \cX
TEST_MATCH(323, "\\cA", "\x01");
TEST_MATCH(324, "\\cj", "\n"); // lowercase is uppercased first
TEST_MATCH(325, "\\cI", "\t");
TEST_MATCH(326, "\\c[", "\x1b"); // ESC
TEST_MATCH(327, "\\c?", "\x7f"); // DEL
TEST_MATCH(328, "[\\cA-\\cZ]+", "\x01\x0a\x1a");
TEST_NOT_MATCH(329, "\\cA", "\x02");
TEST_MATCH(330, "abc", "abc"); // literal c is unaffected

#if NOTRE_CNTTP_COMPILER_CHECK && defined(__cpp_char8_t)
// grapheme cluster \X (atomic \P{M}\p{M}* approximation);
// "e\u0301" is a decomposed e-acute: two code points, one cluster
CHECK(notre::match<"\\X">(u8"a"sv));
CHECK(notre::match<"\\X">(u8"e\u0301"sv));
CHECK(!notre::match<".">(u8"e\u0301"sv)); // unlike the dot
CHECK(notre::match<"\\X\\X">(u8"e\u0301a"sv));
CHECK(!notre::match<"\\X">(u8"e\u0301a"sv));
CHECK(notre::match<"\\X+">(u8"e\u0301a\u0300u\u0308"sv));
#endif
