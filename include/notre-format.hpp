#ifndef NOTRE_FORMAT_HPP
#define NOTRE_FORMAT_HPP

#include "notre.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <format>
#endif

// With this, std::format and std::print take a match or a group for its text.
// Without it a match can't be formatted in C++20, and C++23 makes a list of its
// characters: ['4', '2']. It isn't a part of notre.hpp, because <format> takes
// longer to read than all of notre.

// libc++ had std::format two versions before it said so.
#if !defined(__cpp_lib_format) &&                                              \
    !(defined(_LIBCPP_VERSION) && __cplusplus >= 202002L)
#error "notre-format.hpp needs std::format: C++20, and GCC 13 or clang 17"
#else

namespace notre::detail {

template <typename Iterator> void take_text(const captured_text<Iterator> &);

/// A match, or a group of it.
template <typename T>
concept found_text = requires(const T &text) { take_text(text); };

} // namespace notre::detail

#ifdef __cpp_lib_format_ranges
// It is a range, but not one that std::format has to go through.
template <std::ranges::input_range T>
  requires std::same_as<T, std::remove_cvref_t<T>> &&
               notre::detail::found_text<T>
inline constexpr std::range_format std::format_kind<T> =
    std::range_format::disabled;
#endif

/// All that can stand between { and } is the same as for a std::string_view.
template <notre::detail::found_text T, typename Char>
  requires std::same_as<Char, typename T::char_type>
struct std::formatter<T, Char>
    : std::formatter<std::basic_string_view<Char>, Char> {
  template <typename Context>
  auto format(const T &text, Context &context) const {
    using as_view = std::formatter<std::basic_string_view<Char>, Char>;
    if constexpr (notre::detail::is_one_piece<decltype(text.begin())>) {
      return as_view::format(text.to_view(), context);
    } else { // in a std::deque, for example
      return as_view::format(text.to_string(), context);
    }
  }
};

#endif
#endif
