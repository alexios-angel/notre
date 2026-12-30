#ifndef NOTRE_ATOMS_UNICODE_HPP
#define NOTRE_ATOMS_UNICODE_HPP

#include "flags_and_modes.hpp"
#include "sets.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstdint>
#include <string_view>
#include <type_traits>
#endif

// This has no more than the names of the functions. What they do is in
// unicode-db.hpp, which only patterns with \p need. It needs <cstdint>.
#include "../unicode-db/unicode_interface.hpp"

// Properties of Unicode, as types.

namespace notre {

/// What a property says about a character.
enum class property_type : unsigned char {
  binary, ///< whether it is something: \p{Lu}
  script, ///< and so on: what it has, as in \p{script=Greek}
  script_extension,
  age,
  block,
  unknown,
};

/// Characters for which a property is true, or has a value. Type is the
/// property or the value.
template <typename T, T Type> struct binary_property;

/// Characters for which a property has a value.
template <typename T, T Type, auto Value> struct property;

template <auto Type>
using make_binary_property =
    binary_property<std::remove_const_t<decltype(Type)>, Type>;
template <auto Type, auto Value>
using make_property =
    property<std::remove_const_t<decltype(Type)>, Type, Value>;

/// \p{Lu} and all others that are either true or not. When case doesn't matter,
/// \p{Lu}, \p{Ll} and \p{Lt} are all letters that have a case, as in PCRE2.
template <uni::detail::binary_prop Property>
struct binary_property<uni::detail::binary_prop, Property> {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &how) noexcept {
    constexpr auto any_case = uni::detail::without_case(Property);
    return how.case_insensitive
               ? uni::detail::get_binary_prop<any_case>(detail::code_of(c))
               : uni::detail::get_binary_prop<Property>(detail::code_of(c));
  }
};

/// \p{script=Greek}, characters that belong to this script and to no other
template <uni::script Script> struct binary_property<uni::script, Script> {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &) noexcept {
    return uni::cp_script(detail::code_of(c)) == Script;
  }
};

/// \p{script_extension=Greek}, which \p{Greek} means, too: all that are used
/// in this script
template <uni::script Script>
struct property<property_type, property_type::script_extension, Script> {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &) noexcept {
    return uni::detail::is_used_in<Script>(detail::code_of(c));
  }
};

/// \p{age=10.0}, all that this version of Unicode has
template <uni::version Age> struct binary_property<uni::version, Age> {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &) noexcept {
    const uni::version since = uni::cp_age(detail::code_of(c));
    return !uni::detail::is_unassigned(since) && since <= Age;
  }
};

/// \p{block=Emoticons}
template <uni::block Block> struct binary_property<uni::block, Block> {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &) noexcept {
    return uni::detail::is_in_block<Block>(detail::code_of(c));
  }
};

namespace detail {

template <typename T, typename = void>
inline constexpr bool is_complete = false;
template <typename T>
inline constexpr bool is_complete<T, std::void_t<decltype(sizeof(T))>> = true;

/// Whether the tables of Unicode are there. If they aren't, the pattern P gives
/// an error that says how to get them.
template <const auto &P, typename Tables = uni::detail::tables>
constexpr bool has_tables() {
  static_assert(is_complete<Tables>,
                "notre: this pattern needs the tables of Unicode. Include "
                "notre-unicode.hpp instead of notre.hpp");
  return is_complete<Tables>;
}

/// The text between the braces of \p{...}: a name, or a property and its value.
/// The reader takes only ASCII characters there.
template <size_t Size> struct property_text {
  property_type type = property_type::binary;
  size_t size = 0;
  char text[Size + 2]{};

  constexpr explicit property_text(const char32_t *units) {
    for (size_t i = 0; i < Size; ++i) {
      if (units[i] == U'=' || units[i] == U':') {
        take_type();
      } else {
        text[size++] = static_cast<char>(units[i]);
      }
    }
  }

  /// The name, or the value if there is one.
  constexpr std::string_view value() const { return {text, size}; }

private:
  /// Takes what was in front of a sign. PCRE2 has bidi in front of the names of
  /// all classes for bidirectional text: \p{bc=AL} is \p{bidiAL}.
  constexpr void take_type() {
    const int found = uni::detail::find_name(
        "age 3;bc 0;bidiclass 0;block 4;sc 1;script 1;scriptextension 2;"
        "scriptextensions 2;scx 2;",
        value());
    const bool is_known = found >= 0 && type == property_type::binary;
    type =
        is_known ? static_cast<property_type>(found) : property_type::unknown;
    size = 0;
    if (found == 0) {
      for (const char c : {'b', 'i', 'd', 'i'}) {
        text[size++] = c;
      }
    }
  }
};

} // namespace detail
} // namespace notre

#endif
