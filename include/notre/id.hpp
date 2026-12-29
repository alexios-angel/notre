#ifndef NOTRE__ID__HPP
#define NOTRE__ID__HPP

#include "../ctll/fixed_string.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <type_traits>
#endif

namespace notre {

/// The name of a group, as a type that is made of its characters.
template <auto... Name> struct id {
  static constexpr auto name = ctll::fixed_string<sizeof...(Name)>{{Name...}};
};

template <auto... Left, auto... Right>
constexpr std::bool_constant<std::is_same_v<id<Left...>, id<Right...>>>
operator==(id<Left...>, id<Right...>) noexcept {
  return {};
}

// Nothing else is equal to a name.

template <auto... Name, typename T>
constexpr std::false_type operator==(id<Name...>, T) noexcept {
  return {};
}
template <typename T, auto... Name>
constexpr std::false_type operator==(T, id<Name...>) noexcept {
  return {};
}

} // namespace notre

#endif
