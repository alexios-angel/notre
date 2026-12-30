#ifndef NOTRE_UNICODE_DB_HPP
#define NOTRE_UNICODE_DB_HPP

#include "unicode_data.hpp"
#include "unicode_interface.hpp"
#include "unicode_tables.hpp"

#ifndef UNICODE_DB_IN_A_MODULE
#include <cstddef>
#include <string_view>
#endif

// What the tables of Unicode say about a character.

namespace uni {
namespace detail {

struct tables {};

template <typename Enum> constexpr int number_of(Enum value) {
  return static_cast<int>(value);
}

/// Whether a character belongs to a script, or is used in it: U+30FC, which is
/// Common, makes vowels longer in Hiragana and in Katakana. It is still Common
/// here, as in PCRE2, but not in Unicode's own regular expressions.
template <script S> constexpr bool is_used_in(char32_t c) {
  constexpr auto sets = extensions_with[number_of(S)];
  return cp_script(c) == S || sets.has(extensions[c]);
}

template <block B> constexpr bool is_in_block(char32_t c) {
  constexpr block_range range = block_ranges[number_of(B)];
  return c >= range.first && c <= range.last;
}

/// Whether a character has a property. The first ones are sets of kinds of
/// characters. Those of PCRE2 that begin with x are the last of them, and four
/// which are easier to compute. Classes for bidirectional text come next, and
/// then scripts.
template <binary_prop P> constexpr bool get_binary_prop(char32_t c) {
  if constexpr (P < binary_prop::any) {
    constexpr number_set<4> having = kinds_with[number_of(P)];
    return having.has(kinds[c]);
  } else if constexpr (P == binary_prop::any) {
    return c <= 0x10FFFF;
  } else if constexpr (P == binary_prop::ascii) {
    return c < 0x80;
  } else if constexpr (P == binary_prop::xsp) {
    return c == 0x180E || get_binary_prop<binary_prop::wspace>(c);
  } else if constexpr (P == binary_prop::xuc) { // \u can name them in C and C++
    return c == U'$' || c == U'@' || c == U'`' || (c >= 0xA0 && c < 0xD800) ||
           c >= 0xE000;
  } else if constexpr (P < binary_prop::zzzz) {
    constexpr int which = number_of(P) - number_of(binary_prop::bidi_al);
    return static_cast<int>(bidi_classes[c]) == which;
  } else {
    constexpr int which = number_of(P) - number_of(binary_prop::zzzz);
    return is_used_in<static_cast<script>(which)>(c);
  }
}

template <typename... Parts> constexpr unsigned bits_of(Parts... parts) {
  return (0U | ... | (1U << static_cast<unsigned>(parts)));
}

/// The classes of characters that can come behind one of them in a cluster, as
/// bits. joins() knows the rest of the rules.
constexpr unsigned followers_of(cluster_part last) {
  using part = cluster_part;
  constexpr unsigned marks =
      bits_of(part::extend, part::spacingmark, part::zwj);
  switch (last) {
  case part::cr:
    return bits_of(part::lf);
  case part::lf:
  case part::control:
    return 0;
  case part::prepend:
    return ~bits_of(part::cr, part::lf, part::control);
  case part::l:
    return marks | bits_of(part::l, part::v, part::lv, part::lvt);
  case part::v:
  case part::lv:
    return marks | bits_of(part::v, part::t);
  case part::t:
  case part::lvt:
    return marks | bits_of(part::t);
  default:
    return marks;
  }
}

/// These are the rules in PCRE2's manual. They are those of Unicode, Annex 29,
/// without the one for conjuncts in scripts of India (GB9c).
constexpr bool joins(cluster &now, char32_t c) {
  using part = cluster_part;
  const auto next = static_cast<part>(cluster_part_of_kind[kinds[c]]);
  const bool is_right = (now.followers & bits_of(next)) != 0;
  now.is_in_flag = next == part::regional_indicator && !now.is_in_flag;
  now.followers = followers_of(next);
  if (now.is_in_flag) {
    now.followers |= bits_of(part::regional_indicator);
  }
  if (now.has_picture && next == part::zwj) {
    now.followers |= bits_of(part::picture);
  }
  now.has_picture =
      next == part::picture || (now.has_picture && next == part::extend);
  return is_right;
}

constexpr binary_prop without_case(binary_prop which) {
  const bool is_one_case = which == binary_prop::lu ||
                           which == binary_prop::ll || which == binary_prop::lt;
  return is_one_case ? binary_prop::lc : which;
}

/// Finds a name, or gives what stands for nothing.
template <typename Enum>
constexpr Enum find(std::string_view list, std::string_view name, Enum nothing,
                    int first = 0) {
  const int number = find_name(list, name);
  return number < first ? nothing : static_cast<Enum>(number - first);
}

constexpr binary_prop binary_prop_from_string(std::string_view name) {
  return find(property_names, name, binary_prop::unknown);
}

constexpr script script_from_string(std::string_view name) {
  return find(property_names, name, script::max, number_of(binary_prop::zzzz));
}

constexpr category category_from_string(std::string_view name) {
  const category found = find(property_names, name, category::unassigned,
                              number_of(binary_prop::c));
  return found < category::max ? found : category::unassigned;
}

constexpr block block_from_string(std::string_view name) {
  return find(block_names, name, block::no_block);
}

constexpr version age_from_string(std::string_view name) {
  return find(age_names, name, version::unassigned);
}

constexpr bool is_unknown(binary_prop which) {
  return which == binary_prop::unknown;
}
constexpr bool is_unknown(script which) { return which == script::max; }
constexpr bool is_unknown(block which) { return which == block::no_block; }
constexpr bool is_unassigned(version since) {
  return since == version::unassigned;
}
constexpr bool is_unassigned(category which) {
  return which == category::unassigned;
}

} // namespace detail

constexpr category cp_category(char32_t c) {
  return static_cast<category>(detail::category_of_kind[detail::kinds[c]]);
}

constexpr script cp_script(char32_t c) {
  return static_cast<script>(detail::scripts[c]);
}

/// The version of Unicode in which a character came.
constexpr version cp_age(char32_t c) {
  return static_cast<version>(detail::ages[c]);
}

constexpr block cp_block(char32_t c) {
  std::size_t low = 1;
  std::size_t high = std::size(detail::block_ranges);
  while (low < high) {
    const std::size_t middle = low + (high - low) / 2;
    const bool is_behind = c > detail::block_ranges[middle].last;
    low = is_behind ? middle + 1 : low;
    high = is_behind ? high : middle;
  }
  const bool is_in_it = low < std::size(detail::block_ranges) &&
                        c >= detail::block_ranges[low].first;
  return is_in_it ? static_cast<block>(low) : block::no_block;
}

constexpr bool cp_is_valid(char32_t c) { return c <= 0x10FFFF; }
constexpr bool cp_is_ascii(char32_t c) { return c < 0x80; }
constexpr bool cp_is_assigned(char32_t c) {
  return cp_category(c) != category::unassigned;
}

template <script S> constexpr bool cp_script_is(char32_t c) {
  return cp_script(c) == S;
}

template <property P> constexpr bool cp_property_is(char32_t c) {
  return detail::get_binary_prop<static_cast<detail::binary_prop>(P)>(c);
}

template <category C> constexpr bool cp_category_is(char32_t c) {
  constexpr int first = detail::number_of(detail::binary_prop::c);
  return detail::get_binary_prop<static_cast<detail::binary_prop>(
      first + detail::number_of(C))>(c);
}

/// All scripts in which a character is used.
class script_extensions_view {
public:
  struct sentinel {};

  class iterator {
  public:
    constexpr explicit iterator(char32_t c)
        : set(detail::extensions[c]),
          current(set == 0 ? cp_script(c) : script()) {
      if (set != 0) {
        find_next();
      }
    }

    constexpr script operator*() const { return current; }
    constexpr iterator &operator++() {
      if (set != 0) {
        find_next();
      } else {
        current = script::unknown;
      }
      return *this;
    }
    constexpr iterator operator++(int) {
      const iterator before = *this;
      ++*this;
      return before;
    }

    constexpr bool operator==(sentinel) const {
      return current == script::unknown || current == script::max;
    }
    constexpr bool operator!=(sentinel end) const { return !(*this == end); }

  private:
    constexpr void find_next() {
      int next = detail::number_of(current) + 1;
      while (next < detail::number_of(script::max) &&
             !detail::extensions_with[next].has(set)) {
        ++next;
      }
      current = static_cast<script>(next);
    }

    unsigned set;
    script current;
  };

  constexpr explicit script_extensions_view(char32_t c) : character(c) {}
  constexpr iterator begin() const { return iterator(character); }
  static constexpr sentinel end() { return {}; }

private:
  char32_t character;
};

constexpr script_extensions_view cp_script_extensions(char32_t c) {
  return script_extensions_view(c);
}

/// The number that a character stands for, such as 7 or 1/2, if it does.
class numeric_value {
public:
  constexpr numeric_value() = default;
  constexpr explicit numeric_value(detail::fraction known) : fraction(known) {}

  constexpr bool is_valid() const { return fraction.denominator != 0; }
  constexpr long long numerator() const { return fraction.numerator; }
  constexpr int denominator() const { return fraction.denominator; }
  constexpr double value() const {
    return static_cast<double>(numerator()) / denominator();
  }

private:
  detail::fraction fraction{};
};

constexpr numeric_value cp_numeric_value(char32_t c) {
  return numeric_value(detail::fractions[detail::numbers[c]]);
}

} // namespace uni

#endif
