#ifndef NOTRE_TESTS_PLACES_HPP
#define NOTRE_TESTS_PLACES_HPP

#include <cstddef>
#include <ostream>
#include <string_view>

/// Where a pattern was found, and then its groups, as in "0,3 1,2 -".
struct places {
  char text[80]{};
  size_t size{0};

  constexpr void put(char c) { text[size++] = c; }

  constexpr void put_number(std::ptrdiff_t n) {
    if (n >= 10) {
      put_number(n / 10);
    }
    put(static_cast<char>('0' + n % 10));
  }

  /// Adds a group. One that isn't part of the match is a dash.
  constexpr void add(bool is_set, std::ptrdiff_t begin, std::ptrdiff_t end) {
    if (size > 0) {
      put(' ');
    }
    if (!is_set) {
      put('-');
      return;
    }
    put_number(begin);
    put(',');
    put_number(end);
  }

  friend constexpr bool operator==(const places &one, std::string_view other) {
    return std::string_view(one.text, one.size) == other;
  }

  /// For what GoogleTest says when a test fails.
  friend void PrintTo(const places &one, std::ostream *out) {
    *out << std::string_view(one.text, one.size);
  }
};

#endif
