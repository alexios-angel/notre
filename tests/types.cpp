#include "check.hpp"
#include "parts.hpp"
#include <notre-unicode.hpp>
#include <notre/table.hpp>
#include <type_traits>

// CTRE has a type for each part of a pattern, and patterns can be written as
// such types. A type that is read and made again has to be the same type.

using namespace notre;

struct odd_digits {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &) {
    return c >= '1' && c <= '9' && (c - '0') % 2 == 1;
  }
};

/// Whether a type becomes the same type again. When the test runs, it reads the
/// type once more and has to find the same parts.
template <typename RE> constexpr bool stays() {
  using pattern = detail::pattern_of<RE>;
  return std::is_same_v<detail::ast<pattern::read>, RE> &&
         are_same(detail::read_type<RE>().view(), pattern::read.view());
}

using a = character<'a'>;
using b = character<'b'>;
using name = id<'n', 'o'>;

CHECK(stays<empty>());
CHECK(stays<a>());
CHECK(stays<character<U'\u2026'>>());
CHECK(stays<string<'a', 'b', 'c'>>());
CHECK(stays<sequence<any, a, any>>());
CHECK(stays<sequence<a, grapheme_cluster>>());
CHECK(stays<notre::select<a, string<'b', 'c'>, empty>>());

CHECK(stays<star<a>>());
CHECK(stays<sequence<repeat<2, 5, a>, b>>());
CHECK(stays<lazy_plus<string<'a', 'b'>>>());
CHECK(stays<possessive_repeat<0, 3, notre::select<a, b>>>());

CHECK(stays<set<a, char_range<'0', '9'>>>());
CHECK(stays<negative_set<a, b>>());

CHECK(stays<sequence<capture<1, a>, back_reference<1>>>());
CHECK(stays<sequence<capture<1, a>, subroutine_call<1>>>());
CHECK(stays<sequence<notre::select<capture<1, a>, capture<1, b>>,
                     back_reference<1>>>());
CHECK(stays<sequence<capture_with_name<1, name, a>,
                     back_reference_with_name<name>>>());
CHECK(stays<sequence<a, optional<subroutine_call<0>>, b>>());
CHECK(stays<condition_call<0, a, sequence<b, subroutine_call<0>>>>());
CHECK(
    stays<sequence<capture<1, condition_call<1, a, b>>, subroutine_call<1>>>());
CHECK(stays<sequence<define_group<capture_with_name<1, name, a>>,
                     subroutine_call_with_name<name>>>());
CHECK(stays<sequence<optional<capture<1, a>>, condition_capture<1, a, b>>>());
CHECK(stays<sequence<optional<capture_with_name<1, name, a>>,
                     condition_capture_with_name<name, a, b>>>());

CHECK(stays<sequence<a, atomic_group<star<a>>, b>>());
CHECK(stays<sequence<lookahead_positive<a>, lookahead_negative<b>, any>>());
CHECK(stays<sequence<lookbehind_positive<string<'b', 'a'>, any>, a>>());
CHECK(stays<sequence<lookbehind_negative<a, lookahead_positive<b, any>>, a>>());

CHECK(
    stays<sequence<assert_subject_begin, assert_line_begin, word_boundary>>());
CHECK(
    stays<sequence<assert_subject_end, assert_line_end, not_word_boundary>>());
CHECK(stays<sequence<assert_subject_end_line, match_point_reset, a>>());
CHECK(stays<sequence<assert_search_begin, a>>());
CHECK(stays<sequence<mode_switch<pcre::mode_case_insensitive>, a>>());
CHECK(stays<sequence<mode_switch<pcre::mode_case_sensitive>, a>>());
CHECK(stays<sequence<mode_switch<pcre::mode_not_singleline>, any,
                     mode_switch<pcre::mode_not_multiline>>>());
CHECK(stays<sequence<callout_numbered<7>, a, callout_named<name>>>());

// A long text and a group with a high number have to find room.
CHECK(stays<string<'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k'>>());
CHECK(stays<sequence<capture<40, a>, back_reference<40>>>());

// groups that aren't there
CHECK(detail::read_type<back_reference<1>>().problem == 0);
CHECK(detail::read_type<sequence<capture<2, a>, a, back_reference<1>>>()
          .problem == 0);
CHECK(detail::read_type<
          sequence<capture<1, a>, subroutine_call_with_name<name>>>()
          .problem == 0);

// a type of somebody else counts as a set, if it knows characters
constexpr auto read = detail::read_type<plus<odd_digits>>();
CHECK(read.items[0].kind == detail::item_kind::type);
CHECK(read.items[0].has(U'3', false));
CHECK(!read.items[0].has(U'4', false));

// Sets in sets, which a pattern can only have as types: [b[^a-z]]
using nested = set<b, negative_set<char_range<'a', 'z'>>>;
CHECK(regular_expression<nested>::match("b"));
CHECK(!regular_expression<nested>::match("a"));
CHECK(regular_expression<nested>::match("A"));
CHECK(!regular_expression<
      sequence<mode_switch<pcre::mode_case_insensitive>, nested>>::match("A"));
CHECK(regular_expression<
      sequence<mode_switch<pcre::mode_case_insensitive>, nested>>::match("B"));
CHECK(!regular_expression<negative_set<negate<digit_chars>>>::match("a"));
CHECK(regular_expression<negative_set<negate<digit_chars>>>::match("1"));
CHECK(!regular_expression<set<negative_set<a, b>>>::match("b"));
CHECK(!regular_expression<set<>>::match("a"));
CHECK(regular_expression<negative_set<>>::match("a"));

// A loop that needs more rounds than it may have never matches.
using impossible = repeat<3, 2, string<'a', 'b'>>;
CHECK(!regular_expression<impossible>::match("abab"));
CHECK(!regular_expression<impossible>::match("ababab"));

// An edge can be that of other characters than those of a word.
using digit_edge = boundary<digit_chars>;
CHECK(regular_expression<sequence<a, digit_edge, digit_chars>>::match("a1"));
CHECK(!regular_expression<sequence<any, digit_edge, any>>::match("a-"));
CHECK(regular_expression<sequence<a, not_boundary<digit_chars>, any>>::match(
    "a-"));
