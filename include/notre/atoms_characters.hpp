#ifndef NOTRE_ATOMS_CHARACTERS_HPP
#define NOTRE_ATOMS_CHARACTERS_HPP

#include "flags_and_modes.hpp"
#include "sets.hpp"

// The parts of a pattern that match one character, as types. Any other type
// with such a match_char() can stand beside them.

namespace notre {

/// All characters from A to B: [a-z]
template <auto A, auto B> struct char_range {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &how) noexcept {
    return detail::is_in_item(
        {
            detail::item_kind::range,
            false,
            detail::code_of(A),
            detail::code_of(B),
        },
        detail::code_of(c), how.case_insensitive);
  }
};

/// One character: a
template <auto V> struct character : char_range<V, V> {};

/// All characters that one of its parts has: [a-z_]
template <typename... Content> struct set {
  template <typename CharT>
  static constexpr bool match_char([[maybe_unused]] CharT c,
                                   [[maybe_unused]] const flags &how) noexcept {
    return (Content::match_char(c, how) || ...);
  }
};

/// All characters that none of its parts has: [^a-z_]
template <typename... Content> struct negative_set {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &how) noexcept {
    return !set<Content...>::match_char(c, how);
  }
};

/// All characters that a class or property doesn't have: \P{Lu}
template <typename... Content> struct negate : negative_set<Content...> {};

/// Some characters: [abc]
template <auto... Cs> struct enumeration : set<character<Cs>...> {};

/// \w
using word_chars = set<char_range<'A', 'Z'>, char_range<'a', 'z'>,
                       char_range<'0', '9'>, character<'_'>>;

/// \s
using space_chars = enumeration<' ', '\t', '\n', '\v', '\f', '\r'>;

/// \v, the ends of lines and paragraphs
using vertical_space_chars =
    enumeration<'\n', '\v', '\f', '\r', U'\x85', U'\u2028', U'\u2029'>;

/// \h, every other space
using horizontal_space_chars =
    enumeration<'\t', ' ', U'\xA0', U'\u1680', U'\u180E', U'\u2000', U'\u2001',
                U'\u2002', U'\u2003', U'\u2004', U'\u2005', U'\u2006',
                U'\u2007', U'\u2008', U'\u2009', U'\u200A', U'\u202F',
                U'\u205F', U'\u3000'>;

/// \d
using digit_chars = char_range<'0', '9'>;

/// [:alnum:]
using alphanum_chars =
    set<char_range<'A', 'Z'>, char_range<'a', 'z'>, char_range<'0', '9'>>;

/// [:alpha:]
using alpha_chars = set<char_range<'A', 'Z'>, char_range<'a', 'z'>>;

/// [:xdigit:]
using xdigit_chars =
    set<char_range<'A', 'F'>, char_range<'a', 'f'>, char_range<'0', '9'>>;

/// [:punct:]
using punct_chars =
    enumeration<'!', '"', '#', '$', '%', '&', '\'', '(', ')', '*', '+', ',',
                '-', '.', '/', ':', ';', '<', '=', '>', '?', '@', '[', '\\',
                ']', '^', '_', '`', '{', '|', '}', '~'>;

/// [:ascii:]
using ascii_chars = char_range<'\x00', '\x7F'>;

} // namespace notre

#endif
