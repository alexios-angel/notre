#include "check.hpp"
#include <notre-unicode.hpp>
#include <notre.hpp>
#include <string_view>

template <typename T> struct identify;
template <size_t N> struct number_id;

#if !NOTRE_CNTTP_COMPILER_CHECK
#define NOTRE_CREATE(pattern) (pattern##_notre)
#define NOTRE_SYNTAX(pattern) (pattern##_notre_syntax)
#define NOTRE_GEN(pattern) decltype(pattern##_notre_gen)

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

template <ctll::fixed_string input> constexpr auto gen() {
  constexpr auto _input = input;

  using tmp = typename ctll::parser<notre::pcre, _input, notre::pcre_actions>::
      template output<notre::pcre_context<>>;
  static_assert(tmp(), "Regular Expression contains syntax error.");
  return typename tmp::output_type::stack_type();
}

#define NOTRE_GEN(pattern) decltype(gen<pattern>())
#define NOTRE_CREATE(pattern) create<pattern>()
#define NOTRE_SYNTAX(pattern) syntax<pattern>()

#endif

using namespace notre::literals;
using namespace notre::test_literals;
using namespace std::string_view_literals;

// UTS #18 Level 1: RL1.1: Hex Notation
CHECK(NOTRE_CREATE(U"\\u{1F92A}").match(U"🤪"));
CHECK(NOTRE_CREATE(U"\\u20AC").match(U"€"));
// TODO multiple character inside \u{AA BB CC}
// TODO deal with normalization 1.1.1

// UTS #18 Level 1: RL1.2: Properties
// TODO only \p and \P is not supported
CHECK(NOTRE_SYNTAX(U"\\p{L}"));
CHECK(NOTRE_CREATE(U"[\\p{L}]").match("A"));
CHECK(NOTRE_CREATE(U"[\\p{L}]+").match("ABC"));
CHECK(NOTRE_CREATE(U"[\\P{L}]").match("1"));
CHECK(NOTRE_CREATE(U"[\\P{L}]+").match("123"));
CHECK(NOTRE_SYNTAX(U"\\p{Letter}"));
CHECK(NOTRE_CREATE(U"\\P{Letter}").match(U"1"));
CHECK(NOTRE_CREATE(U"\\P{latin}").match(U"Є"));
CHECK(NOTRE_CREATE(U"[^\\p{latin}\\p{script=Greek}]").match(U"ש"));
CHECK(NOTRE_CREATE(U"\\p{Letter}+").match(u8"abcDEF"));
CHECK(NOTRE_CREATE(U"\\p{Letter}+").match(U"abcDEF"));
CHECK(NOTRE_CREATE(U"\\p{Ll}+").match(U"abcdef"));
CHECK(NOTRE_CREATE(U"\\p{Lu}+").match(U"ABCD"));
CHECK(!NOTRE_CREATE(U"\\p{Lu}+").match(U"ABcD"));

// (?i) turns \p{Lu} into all letters that have cases, but not \p{Uppercase}
CHECK(NOTRE_CREATE(U"(?i)\\p{Lu}+").search(U"aB1").to_view() == U"aB");
CHECK(NOTRE_CREATE(U"(?i)\\p{Lt}+").search(U"aB1").to_view() == U"aB");
CHECK(NOTRE_CREATE(U"(?i)\\p{Uppercase}+").search(U"aB1").to_view() == U"B");
CHECK(NOTRE_CREATE(U"(?i)[^\\p{Uppercase}1]+").search(U"1BaB").to_view() ==
      U"a");
CHECK(NOTRE_CREATE(U"\\p{Nd}+").match(U"1234567890"));
CHECK(!NOTRE_CREATE(U"\\p{Nd}+").match(U"1234567890h"));
CHECK(NOTRE_CREATE(U"\\p{script=Latin}+").match(U"abcd"));
CHECK(NOTRE_CREATE(U"\\p{script=Greek}+").match(U"βΩ"));
CHECK(!NOTRE_CREATE(U"\\p{script=Latin}+").match(U"βΩ"));
CHECK(!NOTRE_CREATE(U"\\p{script=Greek}+").match(U"abcd"));
#if __cpp_char8_t >= 201811
CHECK(NOTRE_CREATE(U"\\p{emoji}+").match(u8"🤪😍"));
CHECK(NOTRE_CREATE("\\p{emoji}+").match(u8"🤪😍"));
#endif
CHECK(NOTRE_CREATE(U"\\p{emoji}+").match(U"🤪😍✨\U0001F3F3"));
CHECK(NOTRE_SYNTAX(U"\\p{sc=greek}+?\\p{Emoji}\\p{sc=greek}+?"));
CHECK(NOTRE_CREATE(U"\\p{sc=greek}+?\\p{Emoji}").match(U"αΩ😍"));
CHECK(NOTRE_CREATE(U"\\p{sc=greek}+?\\p{Emoji}\\p{sc=greek}+?").match(U"α😍Ω"));
CHECK(NOTRE_SYNTAX(U"\\p{age=10.0}"));
CHECK(NOTRE_CREATE(U"\\p{age=10.0}").match(U"🤩"));
CHECK(NOTRE_CREATE(U"\\p{block=misc_pictographs}").match(U"🎉"));
CHECK(NOTRE_CREATE(U"\\p{scx=Hira}+").match(U"ゖ"));

// The comma of U+3001 is common to many scripts.
CHECK(NOTRE_CREATE(U"\\p{script_extension=Hira}").match(U"\u3001"));
CHECK(NOTRE_CREATE(U"\\p{script_extensions=Hira}").match(U"\u3001"));
CHECK(NOTRE_CREATE(U"\\p{scx=Bopo}").match(U"\u3001"));
CHECK(!NOTRE_CREATE(U"\\p{scx=Greek}").match(U"\u3001"));
CHECK(!NOTRE_CREATE(U"\\p{script=Hira}").match(U"\u3001"));
CHECK(NOTRE_CREATE(U"\\P{script=Hira}").match(U"\u3001"));

// What was there in version 10 is there in version 11, too.
CHECK(NOTRE_CREATE(U"\\p{age=11.0}").match(U"🤩"));
CHECK(!NOTRE_CREATE(U"\\p{age=9.0}").match(U"🤩"));
CHECK(!NOTRE_CREATE(U"\\p{age=11.0}").match(U"\x378")); // in no version
CHECK(!NOTRE_CREATE(U"\\p{block=misc_pictographs}").match(U"a"));

CHECK(!NOTRE_SYNTAX(U"\\p{script=nobody}"));
CHECK(!NOTRE_SYNTAX(U"\\p{scx=nobody}"));
CHECK(!NOTRE_SYNTAX(U"\\p{age=never}"));
CHECK(!NOTRE_SYNTAX(U"\\p{block=nowhere}"));
CHECK(!NOTRE_SYNTAX(U"\\p{color=red}"));
CHECK(!NOTRE_SYNTAX(U"\\p{=}"));
CHECK(!NOTRE_SYNTAX(U"\\p{\u014Cu}")); // its low byte is that of an L

// A char stands for a character below 256, never for a negative one.
CHECK(NOTRE_CREATE("\\p{script=Latin}").match("\xE4"sv));
CHECK(NOTRE_CREATE("\\p{scx=Latin}").match("\xE4"sv));
CHECK(NOTRE_CREATE("\\p{block=latin_1_supplement}").match("\xE4"sv));
CHECK(NOTRE_CREATE("\\p{age=1.1}").match("\xE4"sv));
CHECK(NOTRE_CREATE("\\p{Ll}").match("\xE4"sv));

// Programs can ask a property themselves.
template <auto Value> constexpr bool has_umlaut() {
  return notre::make_binary_property<Value>::match_char('\xE4', notre::flags());
}
CHECK(has_umlaut<uni::script::latin>());
CHECK(has_umlaut<uni::version::v1_1>());
CHECK(has_umlaut<uni::block::latin_1_supplement>());
CHECK(notre::make_property<notre::property_type::script_extension,
                           uni::script::latin>::match_char('\xE4',
                                                           notre::flags()));

// identify<decltype(ctll::fixed_string{u8"ěščř"})> a;
// identify<decltype(NOTRE_CREATE(u8"ěščř"))> i;

// identify<NOTRE_GEN(u8"a+")> a;
// identify<NOTRE_GEN(u8"😍")> b;

#if __cpp_char8_t
CHECK(NOTRE_SYNTAX(u8"a+"));
CHECK(NOTRE_SYNTAX(u8"😍+"));
CHECK(NOTRE_CREATE(u8"😍").match(U"😍"));
CHECK(NOTRE_CREATE(u8"😍+").match(U"😍"));
CHECK(NOTRE_CREATE(u8"😍+").match(U"😍😍😍😍"));
CHECK(NOTRE_CREATE(u8"[😍a\\x{1F92A}]+").match(U"😍a😍aa😍😍a🤪"));
CHECK(!NOTRE_CREATE(u8"[😍a\\x{1F92A}]+").match(U"😍a😍aa😍😍a🤪x"));

// A result can be a constant, which the program reads later.
constexpr auto m1 = NOTRE_CREATE(u8"[😍a-z\\x{1F92A}]+").match(U"abc😍😍xyz");
CHECK(m1);
CHECK(m1.end() - m1.begin() == 8);
CHECK(*m1.begin() == U'a');
CHECK(m1.size() == 8);
CHECK(m1.data() == &*m1.begin());
CHECK(m1.to_view().data() == &*m1.begin());
CHECK(m1.to_view().length() == 8);
#endif
CHECK(NOTRE_SYNTAX(U"a+"));
CHECK(NOTRE_SYNTAX(U"😍+"));
CHECK(NOTRE_CREATE(U"😍").match(U"😍"));
CHECK(NOTRE_CREATE(U"😍+").match(U"😍"));
CHECK(NOTRE_CREATE(U"😍+").match(U"😍😍😍😍"));
CHECK(NOTRE_CREATE(U"[😍a\\x{1F92A}]+").match(U"😍a😍aa😍😍a🤪"));
CHECK(!NOTRE_CREATE(U"[😍a\\x{1F92A}]+").match(U"😍a😍aa😍😍a🤪x"));

constexpr auto m2 = NOTRE_CREATE(U"[😍a-z\\x{1F92A}]+").match(U"abc😍😍xyz");
CHECK(m2.to_view().length() == 8);

#if __cpp_char8_t >= 201811
CHECK(NOTRE_CREATE(u8"😍+").match(u8"😍😍😍"));
CHECK(NOTRE_CREATE(U"[ěščřabc]+").match(U"ěěcěěař"));
CHECK(NOTRE_CREATE(u"ěščř").match(u8"ěščř"));
CHECK(NOTRE_CREATE(L"ěščř").match(u8"ěščř"));
CHECK(NOTRE_CREATE(u8"ěščř").match(u8"ěščř"));
#endif

CHECK(NOTRE_SYNTAX("\\p{Latin}"));
CHECK(!NOTRE_SYNTAX("\\p{Latin42}"));

CHECK(NOTRE_CREATE("\\p{Latin}").match("a"sv));
CHECK(!NOTRE_CREATE("\\p{Emoji}").match("a"sv));
