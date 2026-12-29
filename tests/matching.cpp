#include "check.hpp"
#include <notre.hpp>
#include <string_view>

template <typename Subject, typename Pattern>
constexpr bool match(Subject input, Pattern) {
  return notre::regular_expression<Pattern>::match(input);
}

template <typename Subject, typename Pattern>
constexpr bool search(Subject input, Pattern) {
  return notre::regular_expression<Pattern>::search(input);
}

template <typename Subject, typename Pattern>
constexpr bool starts_with(Subject input, Pattern) {
  return notre::regular_expression<Pattern>::starts_with(input);
}

template <typename Subject, typename Pattern>
constexpr auto multiline_match(Subject input, Pattern) {
  return notre::regular_expression<Pattern>::multiline_match(input);
}

template <typename Subject, typename Pattern>
constexpr auto multiline_search(Subject input, Pattern) {
  return notre::regular_expression<Pattern>::multiline_search(input);
}

template <typename Subject, typename Pattern>
constexpr auto multiline_starts_with(Subject input, Pattern) {
  return notre::regular_expression<Pattern>::multiline_starts_with(input);
}

using namespace std::string_view_literals;

CHECK(match("a"sv, notre::character<'a'>()));
CHECK(search("abc"sv, notre::character<'a'>()));
CHECK(search("abc"sv, notre::character<'b'>()));
CHECK(search("abc"sv, notre::character<'c'>()));
CHECK(starts_with("abc"sv, notre::character<'a'>()));
CHECK(!starts_with("abc"sv, notre::character<'b'>()));
CHECK(!match("abc"sv, notre::character<'b'>()));
CHECK(!match("a"sv, notre::character<'b'>()));
CHECK(match("a"sv, notre::any()));
CHECK(match("a"sv, notre::set<notre::char_range<'a', 'z'>>()));
CHECK(match("f"sv, notre::set<notre::char_range<'a', 'z'>>()));
CHECK(match("z"sv, notre::set<notre::char_range<'a', 'z'>>()));
CHECK(!match("Z"sv, notre::set<notre::char_range<'a', 'z'>>()));
CHECK(match(
    "0"sv,
    notre::set<notre::char_range<'a', 'z'>, notre::char_range<'0', '9'>>()));
CHECK(!match(
    "A"sv,
    notre::set<notre::char_range<'a', 'z'>, notre::char_range<'0', '9'>>()));
CHECK(match("0"sv, notre::set<notre::xdigit_chars>()));
CHECK(match("9"sv, notre::set<notre::xdigit_chars>()));
CHECK(match("a"sv, notre::set<notre::xdigit_chars>()));
CHECK(match("f"sv, notre::set<notre::xdigit_chars>()));
CHECK(!match("g"sv, notre::set<notre::xdigit_chars>()));
CHECK(match("abcdef"sv, notre::string<'a', 'b', 'c', 'd', 'e', 'f'>()));
CHECK(!match("abcgef"sv, notre::string<'a', 'b', 'c', 'd', 'e', 'f'>()));
CHECK(match(""sv, notre::string<>()));
CHECK(match("a"sv, notre::select<notre::character<'a'>, notre::character<'b'>,
                                 notre::character<'c'>>()));
CHECK(match("b"sv, notre::select<notre::character<'a'>, notre::character<'b'>,
                                 notre::character<'c'>>()));
CHECK(match("c"sv, notre::select<notre::character<'a'>, notre::character<'b'>,
                                 notre::character<'c'>>()));
CHECK(!match("d"sv, notre::select<notre::character<'a'>, notre::character<'b'>,
                                  notre::character<'c'>>()));
CHECK(match("xy"sv, notre::optional<notre::string<'x', 'y'>>()));
CHECK(match(""sv, notre::optional<notre::string<'x', 'y'>>()));
CHECK(match("abc"sv, notre::sequence<notre::assert_subject_begin,
                                     notre::string<'a', 'b', 'c'>>()));
CHECK(match(
    "def"sv,
    notre::sequence<notre::assert_subject_begin, notre::string<'d', 'e', 'f'>,
                    notre::assert_subject_end>()));
CHECK(!match(
    "a"sv,
    notre::sequence<notre::character<'a'>, notre::assert_subject_begin>()));
CHECK(!match(
    "a"sv,
    notre::sequence<notre::assert_subject_end, notre::character<'a'>>()));

CHECK(match("aaax"sv, notre::sequence<notre::lazy_plus<notre::character<'a'>>,
                                      notre::character<'x'>>()));
CHECK(match("ax"sv, notre::sequence<notre::lazy_plus<notre::character<'a'>>,
                                    notre::character<'x'>>()));
CHECK(!match("x"sv, notre::sequence<notre::lazy_plus<notre::character<'a'>>,
                                    notre::character<'x'>>()));

CHECK(match("aaax"sv,
            notre::sequence<notre::possessive_plus<notre::character<'a'>>,
                            notre::character<'x'>>()));
CHECK(match("ax"sv,
            notre::sequence<notre::possessive_plus<notre::character<'a'>>,
                            notre::character<'x'>>()));
CHECK(!match("x"sv,
             notre::sequence<notre::possessive_plus<notre::character<'a'>>,
                             notre::character<'x'>>()));

CHECK(match("aaax"sv, notre::sequence<notre::lazy_star<notre::character<'a'>>,
                                      notre::character<'x'>>()));
CHECK(match("ax"sv, notre::sequence<notre::lazy_star<notre::character<'a'>>,
                                    notre::character<'x'>>()));
CHECK(match("x"sv, notre::sequence<notre::lazy_star<notre::character<'a'>>,
                                   notre::character<'x'>>()));
CHECK(!match("y"sv, notre::sequence<notre::lazy_star<notre::character<'a'>>,
                                    notre::character<'x'>>()));

CHECK(match("aaax"sv,
            notre::sequence<notre::possessive_star<notre::character<'a'>>,
                            notre::character<'x'>>()));
CHECK(match("ax"sv,
            notre::sequence<notre::possessive_star<notre::character<'a'>>,
                            notre::character<'x'>>()));
CHECK(match("x"sv,
            notre::sequence<notre::possessive_star<notre::character<'a'>>,
                            notre::character<'x'>>()));
CHECK(!match("y"sv,
             notre::sequence<notre::possessive_star<notre::character<'a'>>,
                             notre::character<'x'>>()));

CHECK(!match("aaab"sv,
             notre::sequence<notre::possessive_star<notre::character<'a'>>,
                             notre::string<'a', 'b'>>()));
CHECK(!match("aaab"sv,
             notre::sequence<notre::possessive_plus<notre::character<'a'>>,
                             notre::string<'a', 'b'>>()));
CHECK(!match("ab"sv,
             notre::sequence<notre::possessive_star<notre::character<'a'>>,
                             notre::string<'a', 'b'>>()));
CHECK(!match("aab"sv,
             notre::sequence<notre::possessive_plus<notre::character<'a'>>,
                             notre::string<'a', 'b'>>()));

CHECK(match("aaba"sv,
            notre::sequence<notre::possessive_star<notre::character<'a'>>,
                            notre::string<'b', 'a'>>()));
CHECK(match("aaba"sv,
            notre::sequence<notre::possessive_plus<notre::character<'a'>>,
                            notre::string<'b', 'a'>>()));
CHECK(match("ba"sv,
            notre::sequence<notre::possessive_star<notre::character<'a'>>,
                            notre::string<'b', 'a'>>()));
CHECK(match("aba"sv,
            notre::sequence<notre::possessive_plus<notre::character<'a'>>,
                            notre::string<'b', 'a'>>()));

CHECK(match("aaax"sv,
            notre::sequence<notre::lazy_repeat<3, 0, notre::character<'a'>>,
                            notre::character<'x'>>()));

CHECK(search("aaaaaa"sv, notre::repeat<0, 5, notre::character<'a'>>()));
CHECK(!match("aaaaaa"sv,
             notre::sequence<notre::repeat<0, 5, notre::character<'a'>>,
                             notre::assert_subject_end>()));
CHECK(match("aaaaa"sv,
            notre::sequence<notre::repeat<0, 5, notre::character<'a'>>,
                            notre::assert_subject_end>()));

CHECK(match("aaa"sv, notre::star<notre::character<'a'>>()));
CHECK(match("aaa"sv, notre::plus<notre::character<'a'>>()));
CHECK(match(""sv, notre::star<notre::character<'a'>>()));
CHECK(match("a"sv, notre::plus<notre::character<'a'>>()));

CHECK(match("aaxb"sv, notre::sequence<notre::star<notre::character<'a'>>,
                                      notre::string<'x', 'b'>>()));
CHECK(match("aaxb"sv, notre::sequence<notre::plus<notre::character<'a'>>,
                                      notre::string<'x', 'b'>>()));
CHECK(match("xb"sv, notre::sequence<notre::star<notre::character<'a'>>,
                                    notre::string<'x', 'b'>>()));
CHECK(match("axb"sv, notre::sequence<notre::plus<notre::character<'a'>>,
                                     notre::string<'x', 'b'>>()));

CHECK(match("aaab"sv, notre::sequence<notre::star<notre::character<'a'>>,
                                      notre::string<'a', 'b'>>()));
CHECK(match("aaab"sv, notre::sequence<notre::plus<notre::character<'a'>>,
                                      notre::string<'a', 'b'>>()));
CHECK(match("ab"sv, notre::sequence<notre::star<notre::character<'a'>>,
                                    notre::string<'a', 'b'>>()));
CHECK(match("aab"sv, notre::sequence<notre::plus<notre::character<'a'>>,
                                     notre::string<'a', 'b'>>()));

CHECK(!match("aab"sv,
             notre::sequence<notre::repeat<2, 5, notre::character<'a'>>,
                             notre::string<'a', 'b'>>()));
CHECK(match("aaab"sv,
            notre::sequence<notre::repeat<2, 5, notre::character<'a'>>,
                            notre::string<'a', 'b'>>()));
CHECK(match("aaaab"sv,
            notre::sequence<notre::repeat<2, 5, notre::character<'a'>>,
                            notre::string<'a', 'b'>>()));
CHECK(match("aaaaab"sv,
            notre::sequence<notre::repeat<2, 5, notre::character<'a'>>,
                            notre::string<'a', 'b'>>()));
CHECK(match("aaaaaab"sv,
            notre::sequence<notre::repeat<2, 5, notre::character<'a'>>,
                            notre::string<'a', 'b'>>()));
CHECK(!match("aaaaaaab"sv,
             notre::sequence<notre::repeat<2, 5, notre::character<'a'>>,
                             notre::string<'a', 'b'>>()));

// issue #131
CHECK(match(
    "x"sv,
    notre::sequence<notre::optional<notre::lazy_star<notre::character<'1'>>>,
                    notre::character<'x'>>()));

CHECK(match("1x"sv,
            notre::sequence<
                notre::optional<notre::lazy_optional<notre::character<'1'>>>,
                notre::character<'x'>>()));
CHECK(match(
    "1x"sv,
    notre::sequence<notre::optional<notre::lazy_star<notre::character<'1'>>>,
                    notre::character<'x'>>()));
CHECK(match(
    "1x"sv,
    notre::sequence<notre::optional<notre::lazy_star<notre::character<'1'>>>,
                    notre::character<'x'>>()));
CHECK(match("aaab"sv,
            notre::sequence<
                notre::possessive_plus<notre::optional<notre::character<'a'>>>,
                notre::character<'b'>>()));

CHECK(match(
    "1yx"sv,
    notre::sequence<notre::optional<notre::lazy_star<notre::character<'1'>>,
                                    notre::character<'y'>>,
                    notre::character<'x'>>()));
CHECK(match("aaa"sv,
            notre::possessive_plus<
                notre::select<notre::empty, notre::character<'a'>>>()));

CHECK(match("x"sv,
            notre::repeat<1, 0, notre::repeat<0, 0, notre::character<'x'>>>()));
CHECK(match(
    "x"sv,
    notre::repeat<1, 0, notre::lazy_repeat<0, 0, notre::character<'x'>>>()));
CHECK(match(
    "x"sv,
    notre::repeat<1, 0,
                  notre::possessive_repeat<0, 0, notre::character<'x'>>>()));

CHECK(match(
    "x"sv,
    notre::lazy_repeat<1, 0, notre::repeat<0, 0, notre::character<'x'>>>()));
CHECK(match("x"sv,
            notre::lazy_repeat<
                1, 0, notre::lazy_repeat<0, 0, notre::character<'x'>>>()));
CHECK(match(
    "x"sv, notre::lazy_repeat<
               1, 0, notre::possessive_repeat<0, 0, notre::character<'x'>>>()));

CHECK(match("x"sv, notre::possessive_repeat<
                       1, 0, notre::repeat<0, 0, notre::character<'x'>>>()));
CHECK(match("x"sv,
            notre::possessive_repeat<
                1, 0, notre::lazy_repeat<0, 0, notre::character<'x'>>>()));
CHECK(match(
    "x"sv, notre::possessive_repeat<
               1, 0, notre::possessive_repeat<0, 0, notre::character<'x'>>>()));

CHECK(match("xy"sv,
            notre::sequence<
                notre::repeat<1, 0, notre::repeat<0, 0, notre::character<'x'>>>,
                notre::character<'y'>>()));
CHECK(match(
    "xy"sv,
    notre::sequence<
        notre::repeat<1, 0, notre::lazy_repeat<0, 0, notre::character<'x'>>>,
        notre::character<'y'>>()));
CHECK(match(
    "xy"sv,
    notre::sequence<
        notre::repeat<1, 0,
                      notre::possessive_repeat<0, 0, notre::character<'x'>>>,
        notre::character<'y'>>()));

CHECK(match(
    "xy"sv,
    notre::sequence<
        notre::lazy_repeat<1, 0, notre::repeat<0, 0, notre::character<'x'>>>,
        notre::character<'y'>>()));
CHECK(match(
    "xy"sv,
    notre::sequence<notre::lazy_repeat<
                        1, 0, notre::lazy_repeat<0, 0, notre::character<'x'>>>,
                    notre::character<'y'>>()));
CHECK(
    match("xy"sv,
          notre::sequence<
              notre::lazy_repeat<
                  1, 0, notre::possessive_repeat<0, 0, notre::character<'x'>>>,
              notre::character<'y'>>()));

CHECK(
    match("xy"sv,
          notre::sequence<notre::possessive_repeat<
                              1, 0, notre::repeat<0, 0, notre::character<'x'>>>,
                          notre::character<'y'>>()));
CHECK(match(
    "xy"sv,
    notre::sequence<notre::possessive_repeat<
                        1, 0, notre::lazy_repeat<0, 0, notre::character<'x'>>>,
                    notre::character<'y'>>()));
CHECK(
    match("xy"sv,
          notre::sequence<
              notre::possessive_repeat<
                  1, 0, notre::possessive_repeat<0, 0, notre::character<'x'>>>,
              notre::character<'y'>>()));

CHECK(match("xy"sv,
            notre::sequence<
                notre::repeat<0, 0, notre::repeat<1, 0, notre::character<'x'>>>,
                notre::character<'y'>>()));
CHECK(match(
    "xy"sv,
    notre::sequence<
        notre::repeat<0, 0, notre::lazy_repeat<1, 0, notre::character<'x'>>>,
        notre::character<'y'>>()));
CHECK(match(
    "xy"sv,
    notre::sequence<
        notre::repeat<0, 0,
                      notre::possessive_repeat<1, 0, notre::character<'x'>>>,
        notre::character<'y'>>()));

CHECK(match(
    "xy"sv,
    notre::sequence<
        notre::lazy_repeat<0, 0, notre::repeat<1, 0, notre::character<'x'>>>,
        notre::character<'y'>>()));
CHECK(match(
    "xy"sv,
    notre::sequence<notre::lazy_repeat<
                        0, 0, notre::lazy_repeat<1, 0, notre::character<'x'>>>,
                    notre::character<'y'>>()));
CHECK(
    match("xy"sv,
          notre::sequence<
              notre::lazy_repeat<
                  0, 0, notre::possessive_repeat<1, 0, notre::character<'x'>>>,
              notre::character<'y'>>()));

CHECK(
    match("xy"sv,
          notre::sequence<notre::possessive_repeat<
                              0, 0, notre::repeat<1, 0, notre::character<'x'>>>,
                          notre::character<'y'>>()));
CHECK(match(
    "xy"sv,
    notre::sequence<notre::possessive_repeat<
                        0, 0, notre::lazy_repeat<1, 0, notre::character<'x'>>>,
                    notre::character<'y'>>()));
CHECK(
    match("xy"sv,
          notre::sequence<
              notre::possessive_repeat<
                  1, 0, notre::possessive_repeat<0, 0, notre::character<'x'>>>,
              notre::character<'y'>>()));

// word boundary
CHECK(starts_with("a "sv,
                  notre::sequence<notre::character<'a'>,
                                  notre::boundary<notre::word_chars>>()));
CHECK(starts_with(u8"a "sv,
                  notre::sequence<notre::character<'a'>,
                                  notre::boundary<notre::word_chars>>()));
CHECK(starts_with(
    "aaaa "sv,
    notre::sequence<notre::plus<notre::character<'a'>>,
                    notre::boundary<notre::word_chars>, notre::any>()));
CHECK(starts_with("  aaaa"sv,
                  notre::sequence<notre::plus<notre::any>,
                                  notre::boundary<notre::word_chars>>()));
CHECK(starts_with(
    u8"aaaa "sv,
    notre::sequence<notre::plus<notre::character<'a'>>,
                    notre::boundary<notre::word_chars>, notre::any>()));
CHECK(starts_with(u8"  aaaa"sv,
                  notre::sequence<notre::plus<notre::any>,
                                  notre::boundary<notre::word_chars>>()));
CHECK(match("a ", notre::sequence<notre::character<'a'>, notre::word_boundary,
                                  notre::character<' '>>()));
CHECK(match("ab",
            notre::sequence<notre::character<'a'>, notre::not_word_boundary,
                            notre::character<'b'>>()));

// multiline
CHECK(multiline_match("", notre::assert_subject_begin()));
CHECK(multiline_match("", notre::assert_subject_end()));
CHECK(multiline_match("", notre::assert_line_begin()));
CHECK(multiline_match("", notre::assert_line_end()));
CHECK(multiline_match("", notre::assert_subject_end_line()));
CHECK(!multiline_match("\n", notre::any()));
CHECK(multiline_starts_with("aaa\nbbb", notre::plus<notre::any>()));
CHECK(multiline_starts_with("aaa\nbbb", notre::plus<notre::any>()).size() == 3);
CHECK(multiline_starts_with(
    "aaa\nbbb", notre::sequence<notre::plus<notre::any>, notre::assert_line_end,
                                notre::character<'\n'>>()));
CHECK(multiline_starts_with(
          "aaa\nbbb",
          notre::sequence<notre::plus<notre::any>, notre::assert_line_end,
                          notre::character<'\n'>>())
          .size() == 4);
