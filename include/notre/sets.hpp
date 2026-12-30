#ifndef NOTRE_SETS_HPP
#define NOTRE_SETS_HPP

#include "../unicode-db/letter_cases.hpp"
#include "pattern.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <type_traits>
#endif

// Which characters are in the sets of a pattern.

namespace notre::detail {

/// The code of a character. A char that is negative stands for 128 and more.
template <typename CharT> constexpr char32_t code_of(CharT c) {
  const auto code = static_cast<std::make_unsigned_t<CharT>>(c);
  if constexpr (sizeof(code) > sizeof(char32_t)) {
    return code > 0xFFFFFFFF ? char32_t{0xFFFFFFFF}
                             : static_cast<char32_t>(code);
  } else {
    return static_cast<char32_t>(code);
  }
}

/// The same letter in the other case, if it is one of ASCII.
constexpr char32_t other_case(char32_t c) {
  return is_letter(c) ? c ^ 0x20U : c;
}

/// The next letter that is the same but for its case, if c isn't ASCII. There
/// may be up to four, and behind the last of them comes the first.
constexpr char32_t next_case(char32_t c) {
  return c + static_cast<char32_t>(
                 uni::detail::case_steps[uni::detail::case_kinds[c]]);
}

/// Whether two characters that aren't ASCII differ only in case.
constexpr bool is_next_case(char32_t one, char32_t other) {
  char32_t c = next_case(other);
  while (c != other && c != one) {
    c = next_case(c);
  }
  return c == one;
}

/// Whether two characters are the same. The case is a mode: 0 when it matters,
/// folds when it doesn't in ASCII, and with all_cases it matters nowhere. But a
/// letter of ASCII is never the same as one that isn't.
constexpr bool is_same(char32_t one, char32_t other, unsigned char cases) {
  return one == other || (cases != 0 && one == other_case(other)) ||
         ((cases & all_cases) != 0 && one > 127 && is_next_case(one, other));
}

NOTRE_PER_PROCESSOR constexpr bool is_in_class(char_class which, char32_t c) {
  const class_ranges all = ranges_of(which);
  for (int i = 0; i < all.count; ++i) {
    if (c >= all.ranges[i].low && c <= all.ranges[i].high) {
      return true;
    }
  }
  return false;
}

/// Whether an item names the character, before it is negated.
NOTRE_PER_PROCESSOR constexpr bool names(const set_item &item, char32_t c) {
  return item.kind == item_kind::range
             ? c >= item.low && c <= item.high
             : is_in_class(static_cast<char_class>(item.low), c);
}

/// Whether an item of a set has the character. When case doesn't matter, the
/// item is made larger first, and negated then.
NOTRE_PER_PROCESSOR constexpr bool is_in_item(const set_item &item, char32_t c,
                                              unsigned char cases) {
  bool found =
      item.kind >= item_kind::property
          ? item.has(c, cases != 0)
          : names(item, c) || (cases != 0 && names(item, other_case(c)));
  if ((cases & all_cases) != 0 && item.kind == item_kind::range && !found &&
      c > 127) {
    for (char32_t i = next_case(c); i != c && !found; i = next_case(i)) {
      found = names(item, i);
    }
  }
  return found != item.negative;
}

/// Whether set number me of a pattern has the character.
NOTRE_PER_PROCESSOR constexpr bool is_in_set(const program &code, int me,
                                             char32_t c, unsigned char cases) {
  const char_set &set = code.sets[me];
  bool found = false;
  for (int i = set.first; i < set.first + set.count && !found; ++i) {
    const set_item &item = code.items[i];
    // Most items are ranges, and calls take long while compiling.
    found = item.kind == item_kind::range && cases == 0 && !item.negative
                ? c >= item.low && c <= item.high
                : is_in_item(item, c, cases);
  }
  return found != set.negative;
}

} // namespace notre::detail

#endif
