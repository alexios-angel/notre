#include "check.hpp"
#include <notre.hpp>
#include <string_view>

template <typename Pattern>
constexpr bool match(std::string_view input, Pattern) {
  return bool(
      notre::regular_expression<Pattern>::match(input.begin(), input.end()));
}

template <typename Pattern>
constexpr bool search(std::string_view input, Pattern) {
  return bool(
      notre::regular_expression<Pattern>::search(input.begin(), input.end()));
}

template <typename Pattern>
constexpr bool starts_with(std::string_view input, Pattern) {
  return bool(notre::regular_expression<Pattern>::starts_with(input.begin(),
                                                              input.end()));
}

using namespace std::string_view_literals;

// issue #131
CHECK(match("x"sv,
            notre::sequence<notre::optional<notre::lazy_star<notre::any>>,
                            notre::character<'x'>>()));
CHECK(match("1x"sv,
            notre::sequence<notre::lazy_optional<notre::lazy_star<notre::any>>,
                            notre::character<'x'>>()));
CHECK(match("1x"sv,
            notre::sequence<notre::optional<notre::lazy_star<notre::any>>,
                            notre::character<'x'>>()));
CHECK(match(
    "1x"sv,
    notre::sequence<notre::optional<notre::lazy_star<notre::character<'1'>>>,
                    notre::character<'x'>>()));
CHECK(match(
    "1yx"sv,
    notre::sequence<notre::optional<notre::lazy_star<notre::character<'1'>>,
                                    notre::character<'y'>>,
                    notre::character<'x'>>()));
CHECK(match("aaab"sv,
            notre::sequence<
                notre::possessive_plus<notre::optional<notre::character<'a'>>>,
                notre::character<'b'>>()));
CHECK(match("aaa"sv,
            notre::possessive_plus<
                notre::select<notre::empty, notre::character<'a'>>>()));
CHECK(match(
    "aaa"sv,
    notre::lazy_plus<notre::select<notre::empty, notre::character<'a'>>>()));
CHECK(match("aaaa"sv,
            notre::possessive_plus<notre::lazy_star<notre::character<'a'>>>()));
CHECK(match(""sv, notre::lazy_star<notre::character<'b'>>()));
CHECK(match("aaaa"sv,
            notre::possessive_plus<notre::lazy_star<notre::character<'a'>>,
                                   notre::lazy_star<notre::character<'b'>>>()));
CHECK(match("aaaab"sv,
            notre::possessive_plus<notre::lazy_star<notre::character<'a'>>,
                                   notre::lazy_star<notre::character<'b'>>>()));
