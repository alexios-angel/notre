#ifndef NOTRE_UNICODE_TABLES_HPP
#define NOTRE_UNICODE_TABLES_HPP

#ifndef UNICODE_DB_IN_A_MODULE
#include <cstddef>
#include <cstdint>
#include <string_view>
#endif

// The forms of the tables in unicode_data.hpp.

namespace uni::detail {

/// A number below 256 for each character. Many blocks of 16 characters have the
/// same numbers as another one, and many rows of 32 blocks the same blocks.
struct number_table {
  const unsigned char *rows;
  std::size_t row_count; ///< all characters behind the last row have number 0
  const unsigned char *blocks; ///< the low byte of a number, then the high one
  const unsigned char *numbers;

  constexpr unsigned operator[](char32_t c) const {
    const std::size_t row = c >> 9U;
    if (row >= row_count) {
      return 0;
    }
    const unsigned char *block =
        blocks + byte(rows + row) * 64 + (c >> 4U) % 32 * 2;
    return byte(numbers + (byte(block) + byte(block + 1) * 256) * 16 + c % 16);
  }

private:
  /// MSVC 14.29 takes a byte above 127 for a negative number while compiling.
  static constexpr unsigned byte(const unsigned char *at) {
    return static_cast<unsigned>(*at + 256) % 256;
  }
};

/// A set of small numbers.
template <int Words> struct number_set {
  std::uint64_t words[Words];

  constexpr bool has(unsigned number) const {
    return ((words[number / 64] >> number % 64) & 1U) != 0;
  }
};

struct block_range {
  char32_t first;
  char32_t last;
};

struct fraction {
  long long numerator;
  int denominator;
};

/// The next character of a name that matters, in lower case, or -1 at its end.
constexpr int next_of(std::string_view name, std::size_t &at) {
  while (at < name.size()) {
    const char c = name[at++];
    if (c != ' ' && c != '_' && c != '-' && (c < '\t' || c > '\r')) {
      return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
    }
  }
  return -1;
}

/// Compares the name at the begin of an entry with another one.
constexpr int compare_names(const char *entry, std::string_view name) {
  std::size_t at = 0;
  for (;; ++entry) {
    const int known = *entry == ' ' ? -1 : *entry;
    const int wanted = next_of(name, at);
    if (known != wanted || known < 0) {
      return known - wanted;
    }
  }
}

/// Finds a name in a text such as "greek 63;grek 63;", which is sorted, and
/// gives its number, or -1.
constexpr int find_name(std::string_view list, std::string_view name) {
  std::size_t low = 0;
  std::size_t high = list.size();
  while (low < high) {
    std::size_t entry = low + (high - low) / 2;
    while (entry > low && list[entry - 1] != ';') {
      --entry;
    }
    std::size_t end = entry;
    int number = 0;
    for (; list[end] != ';'; ++end) {
      const bool is_digit = list[end] >= '0' && list[end] <= '9';
      number = is_digit ? number * 10 + (list[end] - '0') : 0;
    }
    const int order = compare_names(list.data() + entry, name);
    if (order == 0) {
      return number;
    }
    low = order < 0 ? end + 1 : low;
    high = order < 0 ? high : entry;
  }
  return -1;
}

} // namespace uni::detail

#endif
