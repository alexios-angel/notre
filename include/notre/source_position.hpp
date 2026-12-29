#ifndef NOTRE__SOURCE_POSITION__HPP
#define NOTRE__SOURCE_POSITION__HPP

#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <string_view>
#endif

namespace notre {

/// A place in a pattern. Lines and columns begin with 1.
NOTRE_EXPORT struct source_position {
  size_t offset = 0;
  size_t line = 1;
  size_t column = 1;
};

namespace detail {

template <typename Text>
constexpr source_position find_position(const Text &text,
                                        size_t offset) noexcept {
  source_position at{offset < text.size() ? offset : text.size()};
  for (size_t i = 0; i < at.offset; ++i) {
    if (text[i] == '\n') {
      ++at.line;
      at.column = 0;
    }
    ++at.column;
  }
  return at;
}

} // namespace detail

/// Gives the line and column of a place.
NOTRE_EXPORT constexpr source_position locate(std::string_view text,
                                              size_t offset) noexcept {
  return detail::find_position(text, offset);
}

} // namespace notre

#endif
