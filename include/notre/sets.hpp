#ifndef NOTRE__SETS__HPP
#define NOTRE__SETS__HPP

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

/// The same letter in the other case. Only ASCII has cases here.
constexpr char32_t other_case(char32_t c) {
  return is_letter(c) ? c ^ 0x20U : c;
}

constexpr bool is_same(char32_t one, char32_t other, bool folds) {
  return one == other || (folds && one == other_case(other));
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
                                              bool folds) {
  const bool found =
      item.kind >= item_kind::property
          ? item.has(c, folds)
          : names(item, c) || (folds && names(item, other_case(c)));
  return found != item.negative;
}

/// Whether set number me of a pattern has the character.
NOTRE_PER_PROCESSOR constexpr bool is_in_set(const program &code, int me,
                                             char32_t c, bool folds) {
  const char_set &set = code.sets[me];
  bool found = false;
  for (int i = set.first; i < set.first + set.count && !found; ++i) {
    const set_item &item = code.items[i];
    // Most items are ranges, and calls take long while compiling.
    found = item.kind == item_kind::range && !folds && !item.negative
                ? c >= item.low && c <= item.high
                : is_in_item(item, c, folds);
  }
  return found != set.negative;
}

} // namespace notre::detail

#endif
