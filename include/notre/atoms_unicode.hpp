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
  unknown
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
  static constexpr bool is_one_case =
      Property == uni::detail::binary_prop_from_string("lu") ||
      Property == uni::detail::binary_prop_from_string("ll") ||
      Property == uni::detail::binary_prop_from_string("lt");
  static constexpr uni::detail::binary_prop any_case =
      is_one_case ? uni::detail::binary_prop_from_string("lc") : Property;

  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &how) noexcept {
    return how.case_insensitive
               ? uni::detail::get_binary_prop<any_case>(detail::code_of(c))
               : uni::detail::get_binary_prop<Property>(detail::code_of(c));
  }
};

/// \p{script=Greek}
template <uni::script Script> struct binary_property<uni::script, Script> {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &) noexcept {
    return uni::cp_script(detail::code_of(c)) == Script;
  }
};

/// \p{script_extension=Greek}
template <uni::script Script>
struct property<property_type, property_type::script_extension, Script> {
  template <typename CharT>
  static constexpr bool match_char(CharT c, const flags &) noexcept {
    bool found = false;
    for (const uni::script one :
         uni::cp_script_extensions(detail::code_of(c))) {
      found = found || one == Script;
    }
    return found;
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
    return uni::cp_block(detail::code_of(c)) == Block;
  }
};

namespace detail {

/// The text between the braces of \p{...}, in which only ASCII has a meaning.
template <size_t Size> struct property_text {
  char text[Size + 1]{};
  size_t name_size = 0; ///< up to the sign =, or all

  constexpr explicit property_text(const char32_t *units) {
    for (size_t i = 0; i < Size; ++i) {
      text[i] = units[i] < 128 ? static_cast<char>(units[i]) : '?';
      if (text[i] != '=' && name_size == i) {
        ++name_size;
      }
    }
  }

  constexpr std::string_view name() const { return {text, name_size}; }
  constexpr std::string_view value() const {
    return {text + name_size + 1, Size - name_size - 1};
  }

  constexpr property_type type() const {
    struct {
      const char *name;
      property_type type;
    } const known[]{{"script", property_type::script},
                    {"sc", property_type::script},
                    {"script_extension", property_type::script_extension},
                    {"scx", property_type::script_extension},
                    {"age", property_type::age},
                    {"block", property_type::block}};
    if (name_size == Size) {
      return property_type::binary;
    }
    for (const auto &one : known) {
      if (uni::detail::propnamecomp(name(), one.name) == 0) {
        return one.type;
      }
    }
    return property_type::unknown;
  }
};

} // namespace detail
} // namespace notre

#endif
