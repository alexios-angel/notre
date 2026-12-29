#include <notre.hpp>

#include <string_view>

#include "check.hpp"

static constexpr auto pattern = ctll::fixed_string("(?<first>[0-9])[0-9]++");
[[maybe_unused]] static constexpr auto name = ctll::fixed_string("first");

// The numbers in a text, and the first digit of each by the group's name and by
// its number.
constexpr int sum_of_first_digits(std::string_view text) {
  int sum = 0;
#if NOTRE_CNTTP_COMPILER_CHECK
  for (auto match : notre::search_all<"(?<first>[0-9])[0-9]++">(text))
    sum += *match.get<"first">().begin() - '0';
#else
  for (auto match : notre::search_all<pattern>(text))
    sum += *match.get<name>().begin() - '0';
#endif
  int again = 0;
  for (auto match : notre::search_all<pattern>(text))
    again += *match.get<1>().begin() - '0';
  return sum == again ? sum : -1;
}

CHECK(sum_of_first_digits("123,456,768") == 12);
CHECK(sum_of_first_digits("") == 0);

#if NOTRE_CNTTP_COMPILER_CHECK

// All pieces in a row, each in brackets.
struct pieces {
  char text[100]{};
  size_t size{0};

  constexpr void put(char c) { text[size++] = c; }

  template <typename Range> constexpr explicit pieces(Range range) {
    for (auto piece : range) {
      put('[');
      for (char c : piece.to_view()) {
        put(c);
      }
      put(']');
    }
  }

  friend constexpr bool operator==(const pieces &one, std::string_view other) {
    return std::string_view(one.text, one.size) == other;
  }
};

template <ctll::fixed_string Pattern> constexpr pieces all(const char *text) {
  return pieces(notre::search_all<Pattern>(std::string_view(text)));
}
template <ctll::fixed_string Pattern> constexpr pieces parts(const char *text) {
  return pieces(notre::split<Pattern>(std::string_view(text)));
}
template <ctll::fixed_string Pattern>
constexpr pieces tokens(const char *text) {
  return pieces(notre::tokenize<Pattern>(std::string_view(text)));
}

// Behind an empty match the search goes on at the same place, but not with an
// empty match again. The answers are those of PCRE2.
CHECK(all<"a*">("baac") == "[][aa][][]");
CHECK(all<"">("ab") == "[][][]");
CHECK(all<"\\b">("ab c") == "[][][][]");
CHECK(all<"$|a">("aa") == "[a][a][]");
CHECK(all<"|a">("aa") == "[][a][][a][]");
CHECK(all<"a\\K">("aa") == "[][]");
CHECK(all<"(?<=a)">("aba") == "[][]");
CHECK(all<"^a|b">("aab") == "[a][b]");
CHECK(all<"x">("ab") == "");

// The pieces between these matches, as in Python.
CHECK(parts<",">("a,b,,c") == "[a][b][][c]");
CHECK(parts<",">("a,") == "[a][]");
CHECK(parts<",">("") == "[]");
CHECK(parts<"">("ab") == "[][a][b][]");
CHECK(parts<"^a">("aaa") == "[][aa]");
CHECK(parts<" *">("a  b") == "[][a][][b][]");

// Tokens begin where the last one ended, and there is none at the end.
CHECK(tokens<"[a-z]|[0-9]+">("a12b-c") == "[a][12][b]");
CHECK(tokens<"a*">("aab") == "[aa][]");
CHECK(tokens<"a*">("aa") == "[aa]");
CHECK(tokens<"|b">("bb") == "[][b][][b]");

#endif
