#include "check.hpp"
#include <notre.hpp>
#include <string_view>

#if !NOTRE_CNTTP_COMPILER_CHECK
#define NOTRE_CREATE(pattern) (pattern##_notre)
#define NOTRE_SYNTAX(pattern) (pattern##_notre_syntax)
#else

template <ctll::fixed_string input> constexpr auto create() {
  constexpr auto _input = input;

  using tmp = typename ctll::parser<notre::pcre, _input, notre::pcre_actions>::
      template output<notre::pcre_context<>>;
  static_assert(tmp(), "Regular Expression contains syntax error.");
  using re = decltype(front(typename tmp::output_type::stack_type()));
  return notre::regular_expression(re());
}

template <ctll::fixed_string input> constexpr bool syntax() {
  constexpr auto _input = input;

  return ctll::parser<notre::pcre, _input, notre::pcre_actions>::
      template correct_with<notre::pcre_context<>>;
}

#define NOTRE_CREATE(pattern) create<pattern>()
#define NOTRE_SYNTAX(pattern) syntax<pattern>()

#endif

using namespace notre::literals;
using namespace notre::test_literals;
using namespace std::string_view_literals;

CHECK(NOTRE_CREATE("").search("abc"sv));
CHECK(NOTRE_CREATE("abc").match("abc"sv));

CHECK(NOTRE_CREATE("a").match("a"sv));
CHECK(NOTRE_CREATE("a").search("abc"sv));
CHECK(NOTRE_CREATE("b").search("abc"sv));
CHECK(!NOTRE_CREATE("^b").match("abc"sv));
CHECK(!NOTRE_CREATE("b").match("a"sv));
CHECK(NOTRE_CREATE(".").match("a"sv));
CHECK(NOTRE_CREATE(".").search("abc"sv));
CHECK(NOTRE_CREATE("[\\-]").match("-"sv));
CHECK(NOTRE_CREATE("[\\\\]").match("\\"sv));
CHECK(NOTRE_CREATE("[a-z]").match("a"sv));
CHECK(NOTRE_CREATE("[a-z]").match("f"sv));
CHECK(NOTRE_CREATE("[a-z]").match("z"sv));
CHECK(!NOTRE_CREATE("[a-z]").match("Z"sv));
CHECK(NOTRE_CREATE("\\u0050").match("P"sv));
CHECK(NOTRE_CREATE("[\\u0050-\\u0051]").match("Q"sv));
CHECK(NOTRE_CREATE("\u0050").match("P"sv)); // be aware!

CHECK(NOTRE_CREATE("^[\\x30-\\x39]+?$").match("123456789"sv));
CHECK(NOTRE_CREATE("[a-z0-9]").match("0"sv));
CHECK(!NOTRE_CREATE("[a-z0-9]").match("A"sv));
CHECK(NOTRE_CREATE("[[:xdigit:]]").match("0"sv));
CHECK(NOTRE_CREATE("[[:xdigit:]]").match("9"sv));
CHECK(NOTRE_CREATE("[[:xdigit:]]").match("a"sv));
CHECK(NOTRE_CREATE("[[:xdigit:]]").match("A"sv));
CHECK(NOTRE_CREATE("[[:xdigit:]]").match("f"sv));
CHECK(!NOTRE_CREATE("[[:xdigit:]]").match("g"sv));
CHECK(NOTRE_CREATE("abcdef").match("abcdef"sv));
CHECK(!NOTRE_CREATE("abcdef").match("abcGef"sv));
CHECK(NOTRE_CREATE("").match(""sv));
CHECK(NOTRE_CREATE("(?:a|b|c)").match("a"sv));
CHECK(NOTRE_CREATE("(?:a|b|c)").match("b"sv));
CHECK(NOTRE_CREATE("(?:a|b|c)").match("c"sv));
CHECK(!NOTRE_CREATE("(?:a|b|c)").match("d"sv));
CHECK(NOTRE_CREATE("(?:xy)?").match("xy"sv));
CHECK(NOTRE_CREATE("(?:xy)?").match(""sv));
CHECK(NOTRE_CREATE("(?:xy)?").search("zxy"sv));
CHECK(NOTRE_CREATE("(?:xy)?$").search("zxy"sv));
CHECK(!NOTRE_CREATE("~(?:xy)?$").match("zxy"sv));

CHECK(NOTRE_CREATE("^abc").match("abc"sv));
CHECK(NOTRE_CREATE("^def$").match("def"sv));
CHECK(!NOTRE_CREATE("a^").match("a"sv));
CHECK(!NOTRE_CREATE("$a").match("a"sv));

CHECK(NOTRE_CREATE("a+?").search("aaax"sv));
CHECK(NOTRE_CREATE("a+?").search("ax"sv));
CHECK(!NOTRE_CREATE("a+?").match("x"sv));

CHECK(NOTRE_CREATE("a++").search("aaax"sv));
CHECK(NOTRE_CREATE("a++").search("ax"sv));
CHECK(!NOTRE_CREATE("a++").match("x"sv));

CHECK(NOTRE_CREATE("a*?x").match("aaax"sv));
CHECK(NOTRE_CREATE("a*?x").match("ax"sv));
CHECK(NOTRE_CREATE("a*?x").match("x"sv));
CHECK(!NOTRE_CREATE("a*?x").match("y"sv));

CHECK(NOTRE_CREATE("a*+x").match("aaax"sv));
CHECK(NOTRE_CREATE("a*+x").match("ax"sv));
CHECK(NOTRE_CREATE("a*+x").match("x"sv));
CHECK(!NOTRE_CREATE("a*+x").match("y"sv));

CHECK(!NOTRE_CREATE("a*+ab").match("aaab"sv));
CHECK(!NOTRE_CREATE("a++ab").match("aaab"sv));
CHECK(!NOTRE_CREATE("a*+ab").match("ab"sv));
CHECK(!NOTRE_CREATE("a++ab").match("aab"sv));

CHECK(NOTRE_CREATE("a*+ba").match("aaba"sv));
CHECK(NOTRE_CREATE("a++ba").match("aaba"sv));
CHECK(NOTRE_CREATE("a*+ba").match("ba"sv));
CHECK(NOTRE_CREATE("a++ba").match("aba"sv));

CHECK(NOTRE_CREATE("a{3,}x").match("aaax"sv));
CHECK(NOTRE_CREATE("a{3,}x").match("aaaax"sv));

CHECK(NOTRE_CREATE("^a{5}").match("aaaaa"sv));
CHECK(NOTRE_CREATE("^a{5}").search("aaaaaa"sv));
CHECK(!NOTRE_CREATE("^a{5}$").match("aaaaaa"sv));

CHECK(NOTRE_CREATE("a*").match("aaa"sv));
CHECK(NOTRE_CREATE("a+").match("aaa"sv));
CHECK(NOTRE_CREATE("a*").match(""sv));
CHECK(NOTRE_CREATE("a+").match("a"sv));

CHECK(NOTRE_CREATE("a*$").match("aaa"sv));
CHECK(NOTRE_CREATE("a+$").match("aaa"sv));
CHECK(NOTRE_CREATE("a*$").match(""sv));
CHECK(NOTRE_CREATE("a+$").match("a"sv));

CHECK(NOTRE_CREATE("a*xb").match("aaxb"sv));
CHECK(NOTRE_CREATE("a+xb").match("aaxb"sv));
CHECK(NOTRE_CREATE("a*xb").match("xb"sv));
CHECK(NOTRE_CREATE("a+xb").match("axb"sv));

CHECK(NOTRE_CREATE("a*ab").match("aaab"sv));
CHECK(NOTRE_CREATE("a+ab").match("aaab"sv));
CHECK(NOTRE_CREATE("a*ab").match("ab"sv));
CHECK(NOTRE_CREATE("a+ab").match("aab"sv));

CHECK(!NOTRE_CREATE("^a{2,5}ab").match("aab"sv));
CHECK(NOTRE_CREATE("^a{2,5}ab").match("aaab"sv));
CHECK(NOTRE_CREATE("^a{2,5}ab").match("aaaab"sv));
CHECK(NOTRE_CREATE("^a{2,5}ab").match("aaaaab"sv));
CHECK(NOTRE_CREATE("^a{2,5}ab").match("aaaaaab"sv));
CHECK(!NOTRE_CREATE("^a{2,5}ab").match("aaaaaaab"sv));

CHECK(NOTRE_CREATE("[a-z]+[^a-z]+").match("abcdef123456"sv));

CHECK(NOTRE_CREATE("(abc)").match("abc"sv));
CHECK(NOTRE_CREATE("(abc)+").match("abc"sv));
CHECK(NOTRE_CREATE("(abc)+").match("abcabc"sv));
CHECK(NOTRE_CREATE("(abc)+").match("abcabcabc"sv));

CHECK(NOTRE_CREATE("(?<name>abc)").match("abc"sv));
CHECK(NOTRE_CREATE("(?<name>abc)+").match("abc"sv));
CHECK(NOTRE_CREATE("(?<name>abc)+").match("abcabc"sv));
CHECK(NOTRE_CREATE("(?<name>abc)+").match("abcabcabc"sv));
CHECK(!NOTRE_CREATE("(?<name>abc)+").match("name"sv));

CHECK(std::string_view{NOTRE_CREATE("^([a-z]+)").search("abcdef1234"sv)} ==
      "abcdef"sv);
CHECK(std::string_view{NOTRE_CREATE("^([a-z]+)1234").match("abcdef1234"sv)} ==
      "abcdef1234"sv);
CHECK(std::string_view{NOTRE_CREATE("^([a-z])").search("abcdef1234"sv)} ==
      "a"sv);

CHECK(NOTRE_CREATE("^([0-9]+[a-z]+)+").match("123abc456def"sv));
CHECK(NOTRE_CREATE("^([0-9]+[a-z]+)+")
          .match("123abc456def"sv)
          .template get<1>() == "456def"sv);
CHECK(NOTRE_CREATE("^([0-9]+[a-z]+)+")
          .match("123abc456def"sv)
          .template get<0>() == "123abc456def"sv);

CHECK(NOTRE_CREATE("^([0-9]++[a-z]++)+").match("123abc456def"sv));
CHECK(NOTRE_CREATE("^([0-9]++[a-z]++)+")
          .match("123abc456def"sv)
          .template get<1>() == "456def"sv);
CHECK(NOTRE_CREATE("^([0-9]++[a-z]++)+")
          .match("123abc456def"sv)
          .template get<0>() == "123abc456def"sv);

CHECK(NOTRE_CREATE("^([0-9]+?[a-z]+?)+").search("123abc456def"sv));
CHECK(NOTRE_CREATE("^([0-9]+?[a-z]+?)+")
          .search("123abc456def"sv)
          .template get<1>() == "123a"sv);
CHECK(NOTRE_CREATE("^([0-9]+?[a-z]+?)+")
          .search("123abc456def"sv)
          .template get<0>() == "123a"sv);

CHECK(NOTRE_CREATE("^([0-9]+?[a-z]++)+").match("123abc456def"sv));
CHECK(NOTRE_CREATE("^([0-9]+?[a-z]++)+")
          .match("123abc456def"sv)
          .template get<1>() == "456def"sv);
CHECK(NOTRE_CREATE("^([0-9]+?[a-z]++)+")
          .match("123abc456def"sv)
          .template get<0>() == "123abc456def"sv);

CHECK(NOTRE_CREATE("^([a-z]{2})([a-z]{2})").match("abcd"sv).template get<2>() ==
      "cd"sv);
// FIXME  ID support
// static_assert(NOTRE_CREATE("^([a-z]{2})(?<second>[a-z]{2})").match("abcd"sv).template
// get<decltype("second")_id)>() == "cd"sv);

CHECK(NOTRE_CREATE("^([a-z]+):\\g{1}$").match("abc:abc"sv));
CHECK(NOTRE_CREATE("^([a-z]+):\\g{1}$").match("abc:abc"sv).template get<1>() ==
      "abc"sv);
CHECK(!NOTRE_CREATE("^([a-z]+):\\g{1}$").match("abc:abce"sv));
CHECK(NOTRE_CREATE("^([a-z]+)\\g{1}$").match("abcabc"sv));
CHECK(!NOTRE_CREATE("^([a-z]+)\\g{1}$").match("abcabcd"sv));
CHECK(NOTRE_SYNTAX("^([a-z]+)\\g{-1}$"));
CHECK(NOTRE_CREATE("^([a-z]+)\\g{-1}$").match("abcabc"sv));
CHECK(!NOTRE_SYNTAX("^([a-z]+)\\g{-2}$"));
// TODO check for existence of named capture too

CHECK(NOTRE_CREATE("^(?<text>[a-z]+):\\g{text}$").match("abc:abc"sv));

CHECK(NOTRE_CREATE("^abc$").match("abc"sv));
CHECK(NOTRE_CREATE("^abc$").match(L"abc"sv));
// static_assert(NOTRE_CREATE("^abc$").match(u8"abc"sv)); // GCC9.0.1 doesn't
// support a char8_t string_view literals
CHECK(NOTRE_CREATE("^abc$").match(u"abc"sv));
CHECK(NOTRE_CREATE("^abc$").match(U"abc"sv));

CHECK(NOTRE_CREATE(R"(\(\))").match("()"sv));
CHECK(NOTRE_CREATE("\\[\\]").match("[]"sv));
CHECK(NOTRE_CREATE(R"(\[\])").match("[]"sv));

CHECK(NOTRE_CREATE(R"(\[([A-Z]*?)\])").match("[]"sv));
CHECK(NOTRE_CREATE(R"(\[([A-Z]*?)\])").match("[URL]"sv));

CHECK(NOTRE_CREATE(R"(\[([\s\S]*?)\]\(([\s\S]*?)\))")
          .match("[URL](https://cpp.fail/notre)"));

CHECK(NOTRE_CREATE("\\s").match(" "));
CHECK(NOTRE_CREATE("[[:space:]]").match(" "));
CHECK(NOTRE_CREATE("\\h").match(" "));
CHECK(NOTRE_CREATE("\\h").match(L"\x2009"));
CHECK(NOTRE_CREATE("\\v").match("\n"));

CHECK(NOTRE_CREATE("\\S").match("A"));
CHECK(NOTRE_CREATE("\\H").match("A"));
CHECK(NOTRE_CREATE("\\V").match("A"));

CHECK(NOTRE_CREATE("abc").match("abc"));
CHECK(NOTRE_CREATE("[_]").match("_"));
CHECK(NOTRE_CREATE("[()]").match("("));
CHECK(NOTRE_CREATE("[$]").match("$"));
CHECK(NOTRE_CREATE("[*]").match("*"));
CHECK(NOTRE_CREATE("[+]").match("+"));
CHECK(NOTRE_CREATE("[?]").match("?"));
CHECK(NOTRE_CREATE("[{}]").match("{"));
CHECK(NOTRE_CREATE("[(-)]").match("("));
CHECK(NOTRE_CREATE("[(-)]").match(")"));

CHECK(NOTRE_CREATE("[A-Z_a-z]").match("a"));
CHECK(NOTRE_CREATE("[A-Z_a-z]").match("_"));
CHECK(NOTRE_CREATE("[A-Z_a-z]").match("Z"));
// static_assert(NOTRE_CREATE("[-]").match("-"));
// static_assert(NOTRE_CREATE("[-x]").match("x"));
// FIXME: due current limitation of LL1 grammar parser I can make this work
// "[x-]" without significant change in grammar
CHECK(NOTRE_CREATE("<").match("<"));
CHECK(NOTRE_CREATE("(<)").match("<"));
CHECK(NOTRE_CREATE("(<>)").match("<>"));
CHECK(NOTRE_CREATE("(<>?)").match("<"));
CHECK(NOTRE_CREATE("(<?>)").match(">"));
CHECK(NOTRE_CREATE("()").match(""));

CHECK((NOTRE_CREATE("[a-z]") >> NOTRE_CREATE("[0-9]")).match("a9"));
CHECK((NOTRE_CREATE("a") | NOTRE_CREATE("b")).match("a"));
CHECK((NOTRE_CREATE("a") | NOTRE_CREATE("b")).match("b"));
CHECK(!(NOTRE_CREATE("a") | NOTRE_CREATE("b")).match("c"));

CHECK(NOTRE_CREATE("((a)(b))").match("ab"sv).template get<0>() == "ab"sv);
CHECK(NOTRE_CREATE("((a)(b))").match("ab"sv).template get<1>() == "ab"sv);
CHECK(NOTRE_CREATE("((a)(b))").match("ab"sv).template get<2>() == "a"sv);
CHECK(NOTRE_CREATE("((a)(b))").match("ab"sv).template get<3>() == "b"sv);

CHECK(NOTRE_CREATE("^x(?=y)").search("xy"sv).template get<0>() == "x"sv);
CHECK(NOTRE_CREATE("^x(?!a)").search("xy"sv).template get<0>() == "x"sv);

CHECK(NOTRE_CREATE("a(?!3)[0-9]").match("a0"sv));
CHECK(NOTRE_CREATE("a(?!3)[0-9]").match("a9"sv));
CHECK(!NOTRE_CREATE("a(?!3)[0-9]").match("a3"sv));

CHECK(!NOTRE_CREATE(".*(.)\\g{1}.*").match("abcdefghijk"sv));
CHECK(NOTRE_CREATE(".*(.)\\g{1}.*").match("aabcdefghijk"sv));
CHECK(NOTRE_CREATE(".*(.)\\g{1}.*").match("abcdeffghijk"sv));

CHECK(NOTRE_CREATE("(?=.*(.)\\g{1})[a-z]+").match("abcdeffghijk"sv));
CHECK(!NOTRE_CREATE("(?=.*(.)\\g{1}{2})[a-z]+").match("abcddeffghijk"sv));
CHECK(NOTRE_CREATE("(?=.*(.)\\g{1}{2})[a-z]+").match("abcdddeffghijk"sv));

CHECK(NOTRE_CREATE("(?!.*(.)\\g{1})[a-z]+").match("abcdefgh"sv));
CHECK(!NOTRE_CREATE("(?!.*(.)\\g{1})[a-z]+").match("abcdeefgh"sv));

CHECK(NOTRE_CREATE("_").match("_"sv));
CHECK(NOTRE_CREATE("[<]").match("<"sv));
CHECK(NOTRE_CREATE("[>]").match(">"sv));
CHECK(NOTRE_CREATE("[<>]").match("<"sv));
CHECK(NOTRE_CREATE("[<>]+").match("><"sv));

CHECK(NOTRE_CREATE("<[a-z]+>").match("<aloha>"sv));
CHECK(NOTRE_CREATE("(<[a-z]+>)\\g{1}").match("<aloha><aloha>"sv));

// issue #60
CHECK(NOTRE_CREATE("[^\\^]").match("a"sv));
CHECK(NOTRE_CREATE("[^^]").match("a"sv));
CHECK(NOTRE_CREATE("[\\-]").match("-"sv));
// static_assert(NOTRE_CREATE("[-]").match("-"sv));
CHECK(NOTRE_CREATE("[\\--\\-]").match("-"sv));

// issue #131
CHECK(NOTRE_CREATE("(|a)+").match("aaaaaa"sv));

// issue # 187
CHECK(NOTRE_CREATE("\"").match("\""sv));
CHECK(NOTRE_CREATE("[\"]").match("\""sv));
CHECK(NOTRE_CREATE("[^\"]").match("a"sv));
CHECK(NOTRE_CREATE("<").match("<"sv));
CHECK(NOTRE_CREATE("[<]").match("<"sv));
CHECK(NOTRE_CREATE("\\<").match("<"sv));
CHECK(NOTRE_CREATE("[\\<]").match("<"sv));
CHECK(NOTRE_CREATE("[^<]").match("a"sv));

// issue #245
CHECK(NOTRE_CREATE("[\\+\\-]").match("+"sv));
CHECK(NOTRE_CREATE("[\\+\\-]").match("-"sv));
CHECK(NOTRE_CREATE("[[:punct:]]").match("-"));
CHECK(NOTRE_CREATE("[[:punct:]]").match("+"));
CHECK(NOTRE_CREATE("[\\+\\-]").search("a+c"sv));
CHECK(NOTRE_CREATE("^(?=.*?[\\+\\-])[a-z [:punct:]]{8,}$").match("abcdefg-"sv));
CHECK(NOTRE_CREATE("^(?=.*?[\\+\\-])[a-z [:punct:]]{8,}$").match("abcdefg+"sv));
